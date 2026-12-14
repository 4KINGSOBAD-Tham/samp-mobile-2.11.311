#include "VanfestaUI.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include <unistd.h>

#include "samp/main.h"
#include "samp/GUI/gui.h"
#include "samp/Network/Network.h"
#include "samp/Multiplayer/Multiplayer.h"
#include "gta-reversed/game_sa/Render/Sprite.h"
#include "vendor/raknet/BitStream.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"

extern UI* pUI;
extern CNetGame* pNetGame;
extern CGame* pGame;

namespace VanfestaUI
{

// -------------------------------------------------------------------------
// Protocol Constants (identical to PC ASI & VanfestaLegacy Pawn modules)
// -------------------------------------------------------------------------
static constexpr uint8_t VF_INV_PACKET_ID    = 220;
static constexpr uint8_t VF_SPEEDO_PACKET_ID = 221;
static constexpr uint8_t VF_SHOP_PACKET_ID   = 222;
static constexpr uint8_t VF_AUTH_PACKET_ID   = 223;
static constexpr uint8_t VF_HUD_PACKET_ID    = 224;
static constexpr uint8_t VF_ATM_PACKET_ID    = 225;
static constexpr uint8_t VF_PROMPT_PACKET_ID = 226;

static constexpr uint8_t INV_S2C_OPEN   = 1;
static constexpr uint8_t INV_S2C_SYNC   = 2;
static constexpr uint8_t INV_S2C_CLOSE  = 3;
static constexpr uint8_t INV_S2C_ACK    = 4;
static constexpr uint8_t INV_S2C_ITEMS  = 5;

static constexpr uint8_t INV_C2S_HELLO      = 1;
static constexpr uint8_t INV_C2S_REQ_TOGGLE = 2;
static constexpr uint8_t INV_C2S_MOVE_SLOT  = 3;
static constexpr uint8_t INV_C2S_USE_SLOT   = 4;
static constexpr uint8_t INV_C2S_DROP_SLOT  = 5;
static constexpr uint8_t INV_C2S_CLOSE      = 6;
static constexpr uint8_t INV_C2S_GIVE_SLOT  = 7;

static constexpr uint8_t SHOP_S2C_OPEN     = 1;
static constexpr uint8_t SHOP_S2C_CASH     = 2;
static constexpr uint8_t SHOP_S2C_CLOSE    = 3;
static constexpr uint8_t SHOP_C2S_BUY      = 1;
static constexpr uint8_t SHOP_C2S_CLOSE    = 2;
static constexpr uint8_t SHOP_C2S_REQ_OPEN = 3;

static constexpr uint8_t AUTH_S2C_OPEN     = 1;
static constexpr uint8_t AUTH_S2C_CLOSE    = 2;
static constexpr uint8_t AUTH_C2S_LOGIN    = 1;
static constexpr uint8_t AUTH_C2S_REGISTER = 2;
static constexpr uint8_t AUTH_C2S_QUIT     = 3;

static constexpr uint8_t ATM_S2C_OPEN     = 1;
static constexpr uint8_t ATM_S2C_SYNC     = 2;
static constexpr uint8_t ATM_S2C_CLOSE    = 3;
static constexpr uint8_t ATM_C2S_DEPOSIT  = 1;
static constexpr uint8_t ATM_C2S_WITHDRAW = 2;
static constexpr uint8_t ATM_C2S_TRANSFER = 3;
static constexpr uint8_t ATM_C2S_CLOSE    = 4;
static constexpr uint8_t ATM_C2S_REQ_OPEN = 5;

static constexpr int MAX_INV_SLOTS    = 36;
static constexpr int INV_HOTBAR_SLOTS = 6;

// -------------------------------------------------------------------------
// State Structs
// -------------------------------------------------------------------------
struct ItemMeta {
    std::string name;
    std::string desc;
    std::string iconFile;
};

struct InvSlot {
    uint16_t itemId = 0;
    int32_t  amount = 0;
};

struct SpeedoState {
    bool        active    = false;
    uint16_t    speed     = 0;
    uint8_t     gear      = 0;
    uint16_t    rpm       = 850;
    uint8_t     fuel      = 100;
    uint8_t     healthPct = 100;
    uint8_t     flags     = 0;
    std::string vehName   = "Vehicle";
};

struct ShopItemEntry {
    uint16_t itemId = 0;
    int32_t  price  = 0;
};

struct ShopState {
    uint16_t    shopId     = 0;
    int32_t     playerCash = 0;
    std::string shopName   = "Vanfesta Shop";
    std::vector<ShopItemEntry> items;
};

struct AuthState {
    uint8_t     mode = 1;
    std::string username;
    std::string errMsg;
};

struct HudState {
    bool    active = false;
    uint8_t hp     = 100;
    uint8_t armour = 0;
    uint8_t food   = 100;
    uint8_t water  = 100;
};

struct AtmState {
    int32_t     cash     = 0;
    int32_t     bank     = 0;
    std::string username = "Player";
    bool        statusOk = true;
    std::string statusMsg;
};

struct PromptState {
    bool        active = false;
    float       wx     = 0.0f;
    float       wy     = 0.0f;
    float       wz     = 0.0f;
    std::string key    = "N";
    std::string title  = "";
    std::string hint   = "";
};

// -------------------------------------------------------------------------
// Globals
// -------------------------------------------------------------------------
static std::mutex g_Mutex;
static bool g_Initialized = false;
static bool g_ServerAck   = false;
static uint32_t g_LastHelloTick = 0;

static std::array<InvSlot, MAX_INV_SLOTS> g_Slots{};
static std::unordered_map<uint16_t, ItemMeta> g_ItemRegistry = {
    { 1, { "เบอร์เกอร์", "ฟื้นฟูอาหาร +35% และเลือด +10",  "burger.png" } },
    { 2, { "น้ำดื่ม",    "ฟื้นฟูค่าน้ำ +40%",               "water.png"  } },
    { 3, { "เงินสด",     "กดใช้เพื่อนำเงินเข้ากระเป๋าตังค์", "money.png"  } },
};

static bool g_InvOpen     = false;
static bool g_PrevInvOpen = false;
static int  g_SelSlot     = -1;
static int  g_MoveFromSlot = -1;
static char g_SearchBuf[64] = "";

static HudState g_Hud{};
static float g_HudSmoothHp    = 100.0f;
static float g_HudSmoothArm   = 0.0f;
static float g_HudSmoothFood  = 100.0f;
static float g_HudSmoothWater = 100.0f;

static SpeedoState g_Speedo{};
static float g_SmoothSpeed = 0.0f;
static float g_SmoothRpm   = 850.0f;
static float g_SmoothFuel  = 100.0f;
static float g_SmoothHp    = 100.0f;

static bool      g_ShopOpen = false;
static ShopState g_Shop{};
static int       g_ShopSelIdx = -1;
static int       g_ShopBuyQty = 1;

static bool      g_AuthOpen = false;
static AuthState g_Auth{};
static char      g_AuthPassBuf[64]  = "";
static char      g_AuthPass2Buf[64] = "";
static char      g_AuthLocalErr[128] = "";
static int       g_AuthGender = 1;

static bool     g_AtmOpen = false;
static AtmState g_Atm{};
static int      g_AtmTab  = 0;
static char     g_AtmAmtBuf[32]    = "";
static char     g_AtmTargetBuf[16] = "";

static PromptState g_Prompt{};
static ImVec2 g_PromptBoxMin(0, 0);
static ImVec2 g_PromptBoxMax(0, 0);
static bool   g_PromptVisibleOnScreen = false;

static bool IsAnyUiOpen() { return g_InvOpen || g_ShopOpen || g_AuthOpen || g_AtmOpen; }

// Texture cache (RenderWare RwRaster* used by ImGuiWrapper)
static std::unordered_map<std::string, RwRaster*> g_TexCache;
static RwRaster* g_TexInvBg      = nullptr;
static RwRaster* g_TexSpeedoBg   = nullptr;
static RwRaster* g_TexShopBg     = nullptr;
static RwRaster* g_TexAuthBg     = nullptr;
static RwRaster* g_TexAtmBg      = nullptr;
static RwRaster* g_TexHudBg      = nullptr;
static RwRaster* g_TexHudFood    = nullptr;
static RwRaster* g_TexHudWater   = nullptr;

// -------------------------------------------------------------------------
// Android Keyboard Bridge
// -------------------------------------------------------------------------
class VanfestaKeyboardProxy : public Widget
{
public:
    char*  buf = nullptr;
    size_t bufSize = 0;

    void Open(char* targetBuf, size_t size)
    {
        buf = targetBuf;
        bufSize = size;
        if (pUI && pUI->keyboard())
        {
            pUI->keyboard()->show(this);
            if (pUI->keyboard()->input() && targetBuf && targetBuf[0])
            {
                pUI->keyboard()->input()->setInputString(targetBuf);
            }
        }
    }

    void keyboardEvent(const std::string& input) override
    {
        if (buf && bufSize > 0)
        {
            snprintf(buf, bufSize, "%s", input.c_str());
        }
    }
};
static VanfestaKeyboardProxy g_KbProxy;

// -------------------------------------------------------------------------
// Texture Loader (PNG -> RenderWare RwRaster*)
// -------------------------------------------------------------------------
static std::string ResolveAssetPath(const std::string& filename)
{
    if (filename.empty()) return "";

    std::vector<std::string> roots;
    if (g_pszStorage && g_pszStorage[0])
    {
        std::string base(g_pszStorage);
        if (base.back() != '/') base.push_back('/');
        roots.push_back(base);
    }
    roots.push_back("/storage/emulated/0/Android/media/4kingoflegend/");
    roots.push_back("/storage/emulated/0/Android/data/com.kurdish.roleplay/files/");

    const char* prefixes[] = {
        "vanfesta/icons/",
        "vanfesta/",
        "VanfestaInv/icons/",
        "SAMP/vanfesta/",
        "SAMP/VanfestaInv/icons/"
    };

    for (const auto& root : roots)
    {
        for (const char* p : prefixes)
        {
            std::string full = root + p + filename;
            if (access(full.c_str(), F_OK) == 0)
            {
                FLog("[VanfestaUI] Asset found: %s", full.c_str());
                return full;
            }
        }
    }
    FLog("[VanfestaUI] Asset NOT found: %s (storage=%s)", filename.c_str(), g_pszStorage ? g_pszStorage : "null");
    return "";
}

static RwRaster* LoadPngRaster(const std::string& filename)
{
    if (filename.empty()) return nullptr;
    auto it = g_TexCache.find(filename);
    if (it != g_TexCache.end()) return it->second;

    std::string path = ResolveAssetPath(filename);
    if (path.empty())
    {
        g_TexCache[filename] = nullptr;
        return nullptr;
    }

    int w = 0, h = 0, ch = 0;
    unsigned char* rgba = stbi_load(path.c_str(), &w, &h, &ch, 4);
    if (!rgba || w <= 0 || h <= 0)
    {
        if (rgba) stbi_image_free(rgba);
        g_TexCache[filename] = nullptr;
        return nullptr;
    }

    RwImage* probe = RwImageCreate(w, h, 32);
    if (!probe)
    {
        stbi_image_free(rgba);
        g_TexCache[filename] = nullptr;
        return nullptr;
    }
    RwImageAllocatePixels(probe);

    RwInt32 rw = 0, rh = 0, rd = 0, rflags = 0;
    RwImageFindRasterFormat(probe, rwRASTERTYPETEXTURE, &rw, &rh, &rd, &rflags);
    RwImageDestroy(probe);

    if (rw <= 0 || rh <= 0)
    {
        stbi_image_free(rgba);
        g_TexCache[filename] = nullptr;
        return nullptr;
    }

    RwImage* img = RwImageCreate(rw, rh, 32);
    if (!img)
    {
        stbi_image_free(rgba);
        g_TexCache[filename] = nullptr;
        return nullptr;
    }
    RwImageAllocatePixels(img);
    if (!img->cpPixels)
    {
        RwImageDestroy(img);
        stbi_image_free(rgba);
        g_TexCache[filename] = nullptr;
        return nullptr;
    }

    if (rw == w && rh == h)
    {
        for (int y = 0; y < h; ++y)
        {
            memcpy(img->cpPixels + img->stride * y, rgba + (y * w * 4), static_cast<size_t>(w) * 4);
        }
    }
    else
    {
        for (int y = 0; y < rh; ++y)
        {
            int sy = (y * h) / rh;
            if (sy >= h) sy = h - 1;
            uint8_t* dstRow = img->cpPixels + img->stride * y;
            const uint8_t* srcRow = rgba + (sy * w * 4);
            for (int x = 0; x < rw; ++x)
            {
                int sx = (x * w) / rw;
                if (sx >= w) sx = w - 1;
                memcpy(dstRow + x * 4, srcRow + sx * 4, 4);
            }
        }
    }

    RwRaster* raster = RwRasterCreate(rw, rh, rd, rflags);
    if (raster)
    {
        raster = RwRasterSetFromImage(raster, img);
    }
    RwImageDestroy(img);
    stbi_image_free(rgba);

    g_TexCache[filename] = raster;
    return raster;
}

static void EnsureBaseTextures()
{
    static bool tried = false;
    if (tried) return;
    tried = true;
    g_TexInvBg    = LoadPngRaster("main.png");
    g_TexSpeedoBg = LoadPngRaster("speedo_bg.png");
    g_TexShopBg   = LoadPngRaster("shop_bg.png");
    g_TexAuthBg   = LoadPngRaster("auth_bg.png");
    g_TexAtmBg    = LoadPngRaster("atm_bg.png");
    g_TexHudBg    = LoadPngRaster("hud_bg.png");
    g_TexHudFood  = LoadPngRaster("hud_icon_food.png");
    g_TexHudWater = LoadPngRaster("hud_icon_water.png");
}

// -------------------------------------------------------------------------
// RakNet Senders
// -------------------------------------------------------------------------
static void SendBitStream(RakNet::BitStream& bs)
{
    if (!pNetGame || !pNetGame->GetRakClient()) return;
    pNetGame->GetRakClient()->Send(&bs, HIGH_PRIORITY, RELIABLE_ORDERED, 0);
}

static void SendInvPacket(uint8_t subId, int arg1 = -1, int arg2 = -1)
{
    RakNet::BitStream bs;
    bs.Write(VF_INV_PACKET_ID);
    bs.Write(subId);
    if (arg1 >= 0) bs.Write(static_cast<uint8_t>(arg1));
    if (arg2 >= 0) bs.Write(static_cast<uint8_t>(arg2));
    SendBitStream(bs);
}

static void SendShopBuy(uint16_t shopId, uint16_t itemId, uint16_t qty)
{
    RakNet::BitStream bs;
    bs.Write(VF_SHOP_PACKET_ID);
    bs.Write(SHOP_C2S_BUY);
    bs.Write(shopId);
    bs.Write(itemId);
    bs.Write(qty);
    SendBitStream(bs);
}

static void SendShopClose()
{
    RakNet::BitStream bs;
    bs.Write(VF_SHOP_PACKET_ID);
    bs.Write(SHOP_C2S_CLOSE);
    SendBitStream(bs);
}

static void SendShopReqOpen()
{
    RakNet::BitStream bs;
    bs.Write(VF_SHOP_PACKET_ID);
    bs.Write(SHOP_C2S_REQ_OPEN);
    SendBitStream(bs);
}

static void SendAuthLogin(const char* pass)
{
    uint8_t len = static_cast<uint8_t>(std::min(strlen(pass), size_t(63)));
    RakNet::BitStream bs;
    bs.Write(VF_AUTH_PACKET_ID);
    bs.Write(AUTH_C2S_LOGIN);
    bs.Write(len);
    if (len > 0) bs.Write(pass, len);
    SendBitStream(bs);
}

static void SendAuthRegister(uint8_t gender, const char* pass)
{
    uint8_t len = static_cast<uint8_t>(std::min(strlen(pass), size_t(63)));
    RakNet::BitStream bs;
    bs.Write(VF_AUTH_PACKET_ID);
    bs.Write(AUTH_C2S_REGISTER);
    bs.Write(gender);
    bs.Write(len);
    if (len > 0) bs.Write(pass, len);
    SendBitStream(bs);
}

static void SendAuthQuit()
{
    RakNet::BitStream bs;
    bs.Write(VF_AUTH_PACKET_ID);
    bs.Write(AUTH_C2S_QUIT);
    SendBitStream(bs);
}

static void SendAtmDeposit(int32_t amt)
{
    RakNet::BitStream bs;
    bs.Write(VF_ATM_PACKET_ID);
    bs.Write(ATM_C2S_DEPOSIT);
    bs.Write(amt);
    SendBitStream(bs);
}

static void SendAtmWithdraw(int32_t amt)
{
    RakNet::BitStream bs;
    bs.Write(VF_ATM_PACKET_ID);
    bs.Write(ATM_C2S_WITHDRAW);
    bs.Write(amt);
    SendBitStream(bs);
}

static void SendAtmTransfer(int32_t targetId, int32_t amt)
{
    RakNet::BitStream bs;
    bs.Write(VF_ATM_PACKET_ID);
    bs.Write(ATM_C2S_TRANSFER);
    bs.Write(targetId);
    bs.Write(amt);
    SendBitStream(bs);
}

static void SendAtmClose()
{
    RakNet::BitStream bs;
    bs.Write(VF_ATM_PACKET_ID);
    bs.Write(ATM_C2S_CLOSE);
    SendBitStream(bs);
}

static void SendAtmReqOpen()
{
    RakNet::BitStream bs;
    bs.Write(VF_ATM_PACKET_ID);
    bs.Write(ATM_C2S_REQ_OPEN);
    SendBitStream(bs);
}

// -------------------------------------------------------------------------
// Helpers
// -------------------------------------------------------------------------
static std::string ReadStr8(RakNet::BitStream& bs)
{
    uint8_t len = 0;
    if (!bs.Read(len) || len == 0) return "";
    std::string out(len, '\0');
    bs.Read(&out[0], len);
    return out;
}

static ItemMeta GetItemMeta(uint16_t itemId)
{
    auto it = g_ItemRegistry.find(itemId);
    if (it != g_ItemRegistry.end()) return it->second;
    return { "ไอเท็ม #" + std::to_string(itemId), "", "" };
}

static std::string FormatMoney(int32_t val)
{
    bool neg = (val < 0);
    uint64_t v = static_cast<uint64_t>(neg ? -static_cast<int64_t>(val) : static_cast<int64_t>(val));
    std::string s = std::to_string(v);
    for (int i = static_cast<int>(s.length()) - 3; i > 0; i -= 3)
        s.insert(static_cast<size_t>(i), ",");
    return (neg ? "-$" : "$") + s;
}

static float GetTargetFontScale(float targetPx)
{
    float cur = ImGui::GetFontSize();
    if (cur <= 1.0f) return 1.0f;
    return std::clamp(targetPx / cur, 0.45f, 1.5f);
}

static bool DrawTouchInputBox(const char* id, const char* label, char* buf, size_t bufSize,
                              const char* placeholder, bool isPassword, float width)
{
    ImGui::PushID(id);
    if (label && label[0])
    {
        ImGui::TextColored(ImVec4(0.68f, 0.78f, 0.82f, 1.0f), "%s", label);
    }

    std::string display;
    if (buf && buf[0])
    {
        if (isPassword) display.assign(strlen(buf), '*');
        else display = buf;
    }
    else
    {
        display = placeholder ? placeholder : "";
    }

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.08f, 0.13f, 0.16f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.11f, 0.19f, 0.23f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.15f, 0.26f, 0.30f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.20f, 0.82f, 0.60f, 0.45f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.2f);
    ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.03f, 0.5f));

    bool hasText = (buf && buf[0]);
    if (!hasText) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.54f, 0.60f, 1.0f));

    float h = std::max(36.0f, ImGui::GetIO().DisplaySize.y * 0.065f);
    bool clicked = ImGui::Button(display.c_str(), ImVec2(width, h));

    if (!hasText) ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(4);

    if (clicked)
    {
        g_KbProxy.Open(buf, bufSize);
    }
    ImGui::PopID();
    return clicked;
}

// -------------------------------------------------------------------------
// Render: HUD (Packet 224)
// -------------------------------------------------------------------------
static void RenderHudUI()
{
    HudState hud;
    {
        std::lock_guard<std::mutex> lk(g_Mutex);
        hud = g_Hud;
    }
    if (!hud.active) return;

    float dt = ImGui::GetIO().DeltaTime;
    if (dt <= 0.0f || dt > 0.1f) dt = 0.016f;
    float k = std::min(1.0f, dt * 10.0f);
    g_HudSmoothHp    += (static_cast<float>(hud.hp)     - g_HudSmoothHp)    * k;
    g_HudSmoothArm   += (static_cast<float>(hud.armour) - g_HudSmoothArm)   * k;
    g_HudSmoothFood  += (static_cast<float>(hud.food)   - g_HudSmoothFood)  * k;
    g_HudSmoothWater += (static_cast<float>(hud.water)  - g_HudSmoothWater) * k;

    ImVec2 disp = ImGui::GetIO().DisplaySize;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (!dl || disp.x <= 0.0f || disp.y <= 0.0f) return;

    float scale = std::clamp(disp.y / 720.0f, 0.75f, 1.65f);
    float w = 270.0f * scale;
    float h = 68.0f * scale;
    ImVec2 p0(18.0f * scale, disp.y - h - 14.0f * scale);
    ImVec2 p1(p0.x + w, p0.y + h);

    if (g_TexHudBg)
    {
        dl->AddImage((ImTextureID)g_TexHudBg, p0, p1);
    }
    else
    {
        dl->AddRectFilled(p0, p1, IM_COL32(10, 16, 22, 215), 10.0f * scale);
        dl->AddRect(p0, p1, IM_COL32(52, 211, 153, 150), 10.0f * scale, 0, 1.5f);
    }

    auto drawBar = [&](ImVec2 b0, ImVec2 b1, float pct, ImU32 col) {
        pct = std::clamp(pct / 100.0f, 0.0f, 1.0f);
        dl->AddRectFilled(b0, b1, IM_COL32(25, 35, 44, 210), 4.0f * scale);
        if (pct > 0.01f)
        {
            dl->AddRectFilled(b0, ImVec2(b0.x + (b1.x - b0.x) * pct, b1.y), col, 4.0f * scale);
        }
    };

    float pad = 12.0f * scale;
    float barW = w - pad * 2.0f;
    float barH = 11.0f * scale;

    // HP Bar
    ImVec2 hp0(p0.x + pad, p0.y + 12.0f * scale);
    drawBar(hp0, ImVec2(hp0.x + barW, hp0.y + barH), g_HudSmoothHp, IM_COL32(52, 211, 153, 240));

    // Armour (if > 0)
    if (g_HudSmoothArm > 1.0f)
    {
        ImVec2 arm0(p0.x + pad, hp0.y + barH + 4.0f * scale);
        drawBar(arm0, ImVec2(arm0.x + barW, arm0.y + 7.0f * scale), g_HudSmoothArm, IM_COL32(148, 163, 184, 240));
    }

    // Food & Water side-by-side
    float subW = (barW - 8.0f * scale) * 0.5f;
    ImVec2 f0(p0.x + pad, p1.y - 20.0f * scale);
    ImVec2 w0(f0.x + subW + 8.0f * scale, f0.y);
    drawBar(f0, ImVec2(f0.x + subW, f0.y + 9.0f * scale), g_HudSmoothFood, IM_COL32(251, 146, 60, 240));
    drawBar(w0, ImVec2(w0.x + subW, w0.y + 9.0f * scale), g_HudSmoothWater, IM_COL32(56, 189, 248, 240));
}

// -------------------------------------------------------------------------
// Render: Speedometer (Packet 221)
// -------------------------------------------------------------------------
static void RenderSpeedoUI()
{
    SpeedoState sp;
    {
        std::lock_guard<std::mutex> lk(g_Mutex);
        sp = g_Speedo;
    }
    if (!sp.active) return;

    float dt = ImGui::GetIO().DeltaTime;
    if (dt <= 0.0f || dt > 0.1f) dt = 0.016f;
    float k = std::min(1.0f, dt * 12.0f);
    g_SmoothSpeed += (static_cast<float>(sp.speed)     - g_SmoothSpeed) * k;
    g_SmoothRpm   += (static_cast<float>(sp.rpm)       - g_SmoothRpm)   * k;
    g_SmoothFuel  += (static_cast<float>(sp.fuel)      - g_SmoothFuel)  * k;
    g_SmoothHp    += (static_cast<float>(sp.healthPct) - g_SmoothHp)    * k;

    ImVec2 disp = ImGui::GetIO().DisplaySize;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    if (!dl || disp.x <= 0.0f || disp.y <= 0.0f) return;

    float scale = std::clamp(disp.y / 720.0f, 0.75f, 1.55f);
    float w = 260.0f * scale;
    float h = 94.0f * scale;
    ImVec2 p0(disp.x * 0.5f - w * 0.5f, disp.y - h - 14.0f * scale);
    ImVec2 p1(p0.x + w, p0.y + h);

    if (g_TexSpeedoBg)
    {
        dl->AddImage((ImTextureID)g_TexSpeedoBg, p0, p1);
    }
    else
    {
        dl->AddRectFilled(p0, p1, IM_COL32(10, 16, 22, 220), 12.0f * scale);
        dl->AddRect(p0, p1, IM_COL32(52, 211, 153, 170), 12.0f * scale, 0, 1.5f);
    }

    ImFont* font = ImGui::GetFont();
    float pad = 14.0f * scale;

    // Vehicle name
    dl->AddText(font, 14.0f * scale, ImVec2(p0.x + pad, p0.y + 8.0f * scale), IM_COL32(203, 213, 225, 255), sp.vehName.c_str());

    // Speed
    char spdBuf[16];
    snprintf(spdBuf, sizeof(spdBuf), "%d", static_cast<int>(g_SmoothSpeed + 0.5f));
    dl->AddText(font, 32.0f * scale, ImVec2(p0.x + pad, p0.y + 26.0f * scale), IM_COL32(255, 255, 255, 255), spdBuf);
    dl->AddText(font, 12.0f * scale, ImVec2(p0.x + pad + 62.0f * scale, p0.y + 42.0f * scale), IM_COL32(52, 211, 153, 255), "KM/H");

    // Flags (ENG / LOCK / LIGHT)
    bool eng = (sp.flags & 1) != 0;
    bool lck = (sp.flags & 2) != 0;
    bool lgt = (sp.flags & 4) != 0;
    dl->AddText(font, 12.0f * scale, ImVec2(p1.x - 108.0f * scale, p0.y + 10.0f * scale), eng ? IM_COL32(52, 211, 153, 255) : IM_COL32(100, 116, 139, 200), "ENG");
    dl->AddText(font, 12.0f * scale, ImVec2(p1.x - 72.0f * scale,  p0.y + 10.0f * scale), lck ? IM_COL32(248, 113, 113, 255) : IM_COL32(100, 116, 139, 200), "LCK");
    dl->AddText(font, 12.0f * scale, ImVec2(p1.x - 36.0f * scale,  p0.y + 10.0f * scale), lgt ? IM_COL32(250, 204, 21, 255) : IM_COL32(100, 116, 139, 200), "LGT");

    // Fuel & Veh HP bars at bottom
    float barW = (w - pad * 2.0f - 8.0f * scale) * 0.5f;
    float barY = p1.y - 18.0f * scale;
    float barH = 8.0f * scale;

    dl->AddRectFilled(ImVec2(p0.x + pad, barY), ImVec2(p0.x + pad + barW, barY + barH), IM_COL32(30, 41, 59, 220), 4.0f);
    dl->AddRectFilled(ImVec2(p0.x + pad, barY), ImVec2(p0.x + pad + barW * std::clamp(g_SmoothFuel / 100.0f, 0.0f, 1.0f), barY + barH), IM_COL32(250, 204, 21, 240), 4.0f);

    float hpX = p0.x + pad + barW + 8.0f * scale;
    dl->AddRectFilled(ImVec2(hpX, barY), ImVec2(hpX + barW, barY + barH), IM_COL32(30, 41, 59, 220), 4.0f);
    dl->AddRectFilled(ImVec2(hpX, barY), ImVec2(hpX + barW * std::clamp(g_SmoothHp / 100.0f, 0.0f, 1.0f), barY + barH), IM_COL32(52, 211, 153, 240), 4.0f);
}

// -------------------------------------------------------------------------
// Render: 3D Interaction Prompt (Packet 226)
// -------------------------------------------------------------------------
static void RenderPromptUI()
{
    PromptState pr;
    {
        std::lock_guard<std::mutex> lk(g_Mutex);
        pr = g_Prompt;
    }
    if (!pr.active || IsAnyUiOpen())
    {
        g_PromptVisibleOnScreen = false;
        return;
    }

    ImVec2 disp = ImGui::GetIO().DisplaySize;
    ImDrawList* dl = ImGui::GetBackgroundDrawList();
    ImFont* font = ImGui::GetFont();
    if (!dl || !font || disp.x <= 0.0f || disp.y <= 0.0f) return;

    CVector vecIn(pr.wx, pr.wy, pr.wz);
    CVector vecOut(0, 0, 0);
    CSprite::CalcScreenCoors(vecIn, &vecOut, nullptr, nullptr, false, false);

    float cx = disp.x * 0.5f;
    float cy = disp.y * 0.72f;
    if (vecOut.z >= 1.0f && vecOut.x > 40.0f && vecOut.x < disp.x - 40.0f && vecOut.y > 40.0f && vecOut.y < disp.y - 40.0f)
    {
        cx = vecOut.x;
        cy = vecOut.y;
    }

    float scale = std::clamp(disp.y / 720.0f, 0.8f, 1.5f);
    float fsTitle = 16.0f * scale;
    float fsHint  = 13.0f * scale;
    ImVec2 tSz = font->CalcTextSizeA(fsTitle, FLT_MAX, 0.0f, pr.title.c_str());
    ImVec2 hSz = font->CalcTextSizeA(fsHint, FLT_MAX, 0.0f, pr.hint.c_str());

    float keyBox = 34.0f * scale;
    float boxW = std::max(170.0f * scale, keyBox + 28.0f * scale + std::max(tSz.x, hSz.x));
    float boxH = 48.0f * scale;

    ImVec2 p0(cx - boxW * 0.5f, cy - boxH * 0.5f);
    ImVec2 p1(p0.x + boxW, p0.y + boxH);

    g_PromptBoxMin = p0;
    g_PromptBoxMax = p1;
    g_PromptVisibleOnScreen = true;

    dl->AddRectFilled(p0, p1, IM_COL32(10, 18, 24, 228), 10.0f * scale);
    dl->AddRect(p0, p1, IM_COL32(52, 211, 153, 210), 10.0f * scale, 0, 1.6f);

    // Key badge
    ImVec2 k0(p0.x + 8.0f * scale, p0.y + (boxH - keyBox) * 0.5f);
    ImVec2 k1(k0.x + keyBox, k0.y + keyBox);
    dl->AddRectFilled(k0, k1, IM_COL32(16, 185, 129, 240), 7.0f * scale);
    ImVec2 kSz = font->CalcTextSizeA(fsTitle, FLT_MAX, 0.0f, pr.key.c_str());
    dl->AddText(font, fsTitle, ImVec2(k0.x + (keyBox - kSz.x) * 0.5f, k0.y + (keyBox - kSz.y) * 0.5f), IM_COL32(255, 255, 255, 255), pr.key.c_str());

    float tx = k1.x + 10.0f * scale;
    dl->AddText(font, fsTitle, ImVec2(tx, p0.y + 6.0f * scale), IM_COL32(240, 253, 244, 255), pr.title.c_str());
    dl->AddText(font, fsHint,  ImVec2(tx, p0.y + 25.0f * scale), IM_COL32(148, 163, 184, 255), pr.hint.c_str());
}

// -------------------------------------------------------------------------
// Render: Inventory (Packet 220)
// -------------------------------------------------------------------------
static void RenderInventoryUI()
{
    if (!g_InvOpen) return;

    ImVec2 disp = ImGui::GetIO().DisplaySize;
    float winW = disp.x * 0.84f;
    float winH = disp.y * 0.84f;
    float padX = disp.x * 0.015f;
    float padY = disp.y * 0.018f;
    float closeW = disp.x * 0.085f;
    float closeH = disp.y * 0.055f;
    float btnH = disp.y * 0.068f;

    ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_Always);
    ImGui::SetNextWindowPos(ImVec2(disp.x * 0.5f, disp.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.055f, 0.086f, 0.106f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.204f, 0.827f, 0.600f, 0.65f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 14.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padX, padY));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(disp.x * 0.008f, disp.y * 0.012f));

    if (ImGui::Begin("##vf_inv", nullptr, flags))
    {
        if (g_TexInvBg)
        {
            ImVec2 wp = ImGui::GetWindowPos();
            ImVec2 ws = ImGui::GetWindowSize();
            ImGui::GetWindowDrawList()->AddImage((ImTextureID)g_TexInvBg, wp, ImVec2(wp.x + ws.x, wp.y + ws.y), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 80));
        }
        ImGui::SetWindowFontScale(GetTargetFontScale(disp.y * 0.025f));
        // Header
        ImGui::TextColored(ImVec4(0.204f, 0.827f, 0.600f, 1.0f), "VANFESTA INVENTORY");
        ImGui::SameLine();
        if (g_MoveFromSlot >= 0)
        {
            ImGui::TextColored(ImVec4(0.98f, 0.80f, 0.08f, 1.0f), "  [แตะช่องปลายทางเพื่อย้ายช่อง #%d]", g_MoveFromSlot + 1);
        }
        ImGui::SameLine(winW - closeW - padX);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.22f, 0.25f, 0.95f));
        if (ImGui::Button("ปิด##inv_close", ImVec2(closeW, closeH)))
        {
            g_InvOpen = false;
            g_MoveFromSlot = -1;
            SendInvPacket(INV_C2S_CLOSE);
        }
        ImGui::PopStyleColor();
        ImGui::Separator();

        float innerW = winW - padX * 2.0f;
        float leftW = innerW * 0.64f;
        float rightW = innerW - leftW - disp.x * 0.01f;
        float contentH = winH - closeH - padY * 4.5f;

        // Left: Slots Grid
        ImGui::BeginChild("##inv_grid", ImVec2(leftW, contentH), true);
        float cell = std::max(44.0f, (leftW - padX * 3.0f - disp.x * 0.04f) / 6.0f);
        for (int i = 0; i < MAX_INV_SLOTS; ++i)
        {
            if (i == INV_HOTBAR_SLOTS)
            {
                ImGui::Spacing();
                ImGui::Separator();
                ImGui::TextColored(ImVec4(0.58f, 0.64f, 0.72f, 1.0f), "ช่องกระเป๋า (6 - 36)");
            }
            if ((i < INV_HOTBAR_SLOTS && i > 0) || (i > INV_HOTBAR_SLOTS && ((i - INV_HOTBAR_SLOTS) % 6) != 0))
                ImGui::SameLine();

            InvSlot slot{};
            {
                std::lock_guard<std::mutex> lk(g_Mutex);
                slot = g_Slots[i];
            }
            bool hasItem = (slot.itemId > 0 && slot.amount > 0);
            bool selected = (g_SelSlot == i);
            bool movingSrc = (g_MoveFromSlot == i);

            ImGui::PushID(i);
            ImVec2 p0 = ImGui::GetCursorScreenPos();
            if (ImGui::InvisibleButton("##slot", ImVec2(cell, cell)))
            {
                if (g_MoveFromSlot >= 0)
                {
                    if (g_MoveFromSlot != i)
                    {
                        SendInvPacket(INV_C2S_MOVE_SLOT, g_MoveFromSlot, i);
                    }
                    g_SelSlot = i;
                    g_MoveFromSlot = -1;
                }
                else
                {
                    if (g_SelSlot == i && hasItem)
                    {
                        // Double tap -> Use
                        g_InvOpen = false;
                        SendInvPacket(INV_C2S_USE_SLOT, i);
                        SendInvPacket(INV_C2S_CLOSE);
                    }
                    else
                    {
                        g_SelSlot = i;
                    }
                }
            }

            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImVec2 p1(p0.x + cell, p0.y + cell);
            ImU32 bgCol = selected ? IM_COL32(22, 65, 55, 220) : IM_COL32(18, 28, 36, 210);
            ImU32 bdCol = movingSrc ? IM_COL32(250, 204, 21, 255) : (selected ? IM_COL32(52, 211, 153, 255) : IM_COL32(51, 65, 85, 190));
            dl->AddRectFilled(p0, p1, bgCol, 8.0f);
            dl->AddRect(p0, p1, bdCol, 8.0f, 0, (selected || movingSrc) ? 2.0f : 1.0f);

            if (hasItem)
            {
                ItemMeta meta = GetItemMeta(slot.itemId);
                RwRaster* icon = LoadPngRaster(meta.iconFile);
                if (icon)
                {
                    float pad = cell * 0.18f;
                    dl->AddImage((ImTextureID)icon, ImVec2(p0.x + pad, p0.y + pad), ImVec2(p1.x - pad, p1.y - pad));
                }
                else
                {
                    dl->AddCircleFilled(ImVec2(p0.x + cell * 0.5f, p0.y + cell * 0.45f), cell * 0.22f, IM_COL32(52, 211, 153, 210));
                }

                char qty[16];
                snprintf(qty, sizeof(qty), "x%d", slot.amount);
                dl->AddText(ImVec2(p0.x + 5.0f, p0.y + 3.0f), IM_COL32(255, 255, 255, 255), qty);
            }
            ImGui::PopID();
        }
        ImGui::EndChild();

        ImGui::SameLine();

        // Right: Details & Touch Actions
        ImGui::BeginChild("##inv_detail", ImVec2(rightW, contentH), true);
        if (g_SelSlot >= 0 && g_SelSlot < MAX_INV_SLOTS)
        {
            InvSlot slot{};
            {
                std::lock_guard<std::mutex> lk(g_Mutex);
                slot = g_Slots[g_SelSlot];
            }
            if (slot.itemId > 0 && slot.amount > 0)
            {
                ItemMeta meta = GetItemMeta(slot.itemId);
                ImGui::TextColored(ImVec4(0.204f, 0.827f, 0.600f, 1.0f), "%s", meta.name.c_str());
                ImGui::Text("จำนวน: %d", slot.amount);
                ImGui::Separator();
                ImGui::TextWrapped("%s", meta.desc.c_str());
                ImGui::Spacing();

                float bw = rightW - padX * 1.5f;
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.06f, 0.68f, 0.48f, 1.0f));
                if (ImGui::Button("ใช้งานไอเท็ม", ImVec2(bw, btnH)))
                {
                    g_InvOpen = false;
                    SendInvPacket(INV_C2S_USE_SLOT, g_SelSlot);
                    SendInvPacket(INV_C2S_CLOSE);
                }
                ImGui::PopStyleColor();

                if (ImGui::Button(g_MoveFromSlot == g_SelSlot ? "ยกเลิกย้าย" : "ย้าย / สลับช่อง", ImVec2(bw, btnH)))
                {
                    g_MoveFromSlot = (g_MoveFromSlot == g_SelSlot) ? -1 : g_SelSlot;
                }

                if (ImGui::Button("ส่งให้ผู้เล่นอื่น", ImVec2(bw, btnH)))
                {
                    g_InvOpen = false;
                    SendInvPacket(INV_C2S_GIVE_SLOT, g_SelSlot);
                }

                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.22f, 0.25f, 0.95f));
                if (ImGui::Button("ทิ้ง 1 ชิ้น", ImVec2(bw, btnH)))
                {
                    g_InvOpen = false;
                    SendInvPacket(INV_C2S_DROP_SLOT, g_SelSlot);
                    SendInvPacket(INV_C2S_CLOSE);
                }
                ImGui::PopStyleColor();
            }
            else
            {
                ImGui::TextDisabled("ช่อง #%d ว่างเปล่า", g_SelSlot + 1);
            }
        }
        else
        {
            ImGui::TextDisabled("แตะเลือกไอเท็มทางซ้าย\n(แตะซ้ำ 2 ครั้งเพื่อใช้งาน)");
        }
        ImGui::EndChild();
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

// -------------------------------------------------------------------------
// Render: Shop (Packet 222)
// -------------------------------------------------------------------------
static void RenderShopUI()
{
    if (!g_ShopOpen) return;

    ShopState shop;
    {
        std::lock_guard<std::mutex> lk(g_Mutex);
        shop = g_Shop;
    }

    ImVec2 disp = ImGui::GetIO().DisplaySize;
    float winW = disp.x * 0.80f;
    float winH = disp.y * 0.80f;
    float padX = disp.x * 0.015f;
    float padY = disp.y * 0.018f;
    float closeW = disp.x * 0.085f;
    float closeH = disp.y * 0.055f;

    ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_Always);
    ImGui::SetNextWindowPos(ImVec2(disp.x * 0.5f, disp.y * 0.5f), ImGuiCond_Always, ImVec2(0.5f, 0.5f));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.055f, 0.086f, 0.106f, 0.96f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.204f, 0.827f, 0.600f, 0.65f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 14.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padX, padY));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(disp.x * 0.008f, disp.y * 0.012f));

    if (ImGui::Begin("##vf_shop", nullptr, flags))
    {
        if (g_TexShopBg)
        {
            ImVec2 wp = ImGui::GetWindowPos();
            ImVec2 ws = ImGui::GetWindowSize();
            ImGui::GetWindowDrawList()->AddImage((ImTextureID)g_TexShopBg, wp, ImVec2(wp.x + ws.x, wp.y + ws.y), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 80));
        }
        ImGui::SetWindowFontScale(GetTargetFontScale(disp.y * 0.025f));
        ImGui::TextColored(ImVec4(0.204f, 0.827f, 0.600f, 1.0f), "%s", shop.shopName.c_str());
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.98f, 0.80f, 0.08f, 1.0f), "  | เงินสด: %s", FormatMoney(shop.playerCash).c_str());
        ImGui::SameLine(winW - closeW - padX);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.22f, 0.25f, 0.95f));
        if (ImGui::Button("ปิด##shop_close", ImVec2(closeW, closeH)))
        {
            g_ShopOpen = false;
            SendShopClose();
        }
        ImGui::PopStyleColor();
        ImGui::Separator();

        float innerW = winW - padX * 2.0f;
        float leftW = innerW * 0.56f;
        float rightW = innerW - leftW - disp.x * 0.01f;
        float contentH = winH - closeH - padY * 4.5f;

        ImGui::BeginChild("##shop_list", ImVec2(leftW, contentH), true);
        float rowH = disp.y * 0.072f;
        for (int i = 0; i < static_cast<int>(shop.items.size()); ++i)
        {
            const auto& entry = shop.items[i];
            ItemMeta meta = GetItemMeta(entry.itemId);
            bool sel = (g_ShopSelIdx == i);
            ImGui::PushID(i);
            if (sel) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.09f, 0.36f, 0.28f, 1.0f));
            char rowLabel[128];
            snprintf(rowLabel, sizeof(rowLabel), "%s  -  %s", meta.name.c_str(), FormatMoney(entry.price).c_str());
            if (ImGui::Button(rowLabel, ImVec2(leftW - padX * 2.0f, rowH)))
            {
                g_ShopSelIdx = i;
                g_ShopBuyQty = 1;
            }
            if (sel) ImGui::PopStyleColor();
            ImGui::PopID();
        }
        ImGui::EndChild();

        ImGui::SameLine();

        ImGui::BeginChild("##shop_buy", ImVec2(rightW, contentH), true);
        if (g_ShopSelIdx >= 0 && g_ShopSelIdx < static_cast<int>(shop.items.size()))
        {
            const auto& entry = shop.items[g_ShopSelIdx];
            ItemMeta meta = GetItemMeta(entry.itemId);
            RwRaster* icon = LoadPngRaster(meta.iconFile);
            if (icon)
            {
                float iconSz = disp.y * 0.085f;
                ImGui::Image((ImTextureID)icon, ImVec2(iconSz, iconSz));
            }
            ImGui::TextColored(ImVec4(0.204f, 0.827f, 0.600f, 1.0f), "%s", meta.name.c_str());
            ImGui::TextWrapped("%s", meta.desc.c_str());
            ImGui::Separator();

            float qtyBtn = disp.y * 0.062f;
            if (ImGui::Button("-##qtym", ImVec2(qtyBtn, qtyBtn)) && g_ShopBuyQty > 1) g_ShopBuyQty--;
            ImGui::SameLine();
            ImGui::Text("  %d  ", g_ShopBuyQty);
            ImGui::SameLine();
            if (ImGui::Button("+##qtyp", ImVec2(qtyBtn, qtyBtn)) && g_ShopBuyQty < 99) g_ShopBuyQty++;

            int32_t total = entry.price * g_ShopBuyQty;
            ImGui::TextColored(ImVec4(0.98f, 0.80f, 0.08f, 1.0f), "รวม: %s", FormatMoney(total).c_str());
            ImGui::Spacing();

            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.06f, 0.68f, 0.48f, 1.0f));
            if (ImGui::Button("ซื้อเลย", ImVec2(rightW - padX * 1.5f, disp.y * 0.075f)))
            {
                SendShopBuy(shop.shopId, entry.itemId, static_cast<uint16_t>(g_ShopBuyQty));
                g_ShopOpen = false;
                SendShopClose();
            }
            ImGui::PopStyleColor();
        }
        else
        {
            ImGui::TextDisabled("เลือกสินค้าที่ต้องการซื้อ");
        }
        ImGui::EndChild();
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

// -------------------------------------------------------------------------
// Render: Auth (Packet 223)
// -------------------------------------------------------------------------
static void RenderAuthUI()
{
    if (!g_AuthOpen) return;

    AuthState auth;
    {
        std::lock_guard<std::mutex> lk(g_Mutex);
        auth = g_Auth;
    }

    ImVec2 disp = ImGui::GetIO().DisplaySize;
    bool kbOpen = (pUI && pUI->keyboard() && pUI->keyboard()->visible());
    float winW = disp.x * 0.56f;
    float winH = kbOpen ? (disp.y * 0.52f) : (disp.y * 0.74f);
    float posY = kbOpen ? (winH * 0.5f + disp.y * 0.02f) : (disp.y * 0.5f);
    float padX = disp.x * 0.018f;
    float padY = disp.y * 0.020f;
    float btnH = disp.y * 0.068f;

    ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_Always);
    ImGui::SetNextWindowPos(ImVec2(disp.x * 0.5f, posY), ImGuiCond_Always, ImVec2(0.5f, 0.5f));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.055f, 0.086f, 0.106f, 0.97f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.204f, 0.827f, 0.600f, 0.70f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 14.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padX, padY));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(disp.x * 0.008f, disp.y * 0.012f));

    if (ImGui::Begin("##vf_auth", nullptr, flags))
    {
        if (g_TexAuthBg)
        {
            ImVec2 wp = ImGui::GetWindowPos();
            ImVec2 ws = ImGui::GetWindowSize();
            ImGui::GetWindowDrawList()->AddImage((ImTextureID)g_TexAuthBg, wp, ImVec2(wp.x + ws.x, wp.y + ws.y), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 80));
        }
        ImGui::SetWindowFontScale(GetTargetFontScale(disp.y * 0.026f));
        bool isLogin = (auth.mode == 1);
        ImGui::TextColored(ImVec4(0.204f, 0.827f, 0.600f, 1.0f),
            isLogin ? "เข้าสู่ระบบ | VANFESTA LEGACY" : "สมัครสมาชิก | VANFESTA LEGACY");
        ImGui::Text("ตัวละคร: %s", auth.username.c_str());
        ImGui::Separator();

        float fw = winW - padX * 2.0f;
        DrawTouchInputBox("##auth_p1", "รหัสผ่าน (แตะเพื่อพิมพ์)", g_AuthPassBuf, sizeof(g_AuthPassBuf), "กรอกรหัสผ่าน...", true, fw);

        if (!isLogin)
        {
            DrawTouchInputBox("##auth_p2", "ยืนยันรหัสผ่าน", g_AuthPass2Buf, sizeof(g_AuthPass2Buf), "กรอกรหัสผ่านอีกครั้ง...", true, fw);
            ImGui::Spacing();
            float gw = (fw - disp.x * 0.008f) * 0.5f;
            ImGui::PushStyleColor(ImGuiCol_Button, g_AuthGender == 1 ? ImVec4(0.10f, 0.50f, 0.85f, 1.0f) : ImVec4(0.14f, 0.20f, 0.25f, 1.0f));
            if (ImGui::Button("เพศชาย", ImVec2(gw, btnH))) g_AuthGender = 1;
            ImGui::PopStyleColor();
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, g_AuthGender == 0 ? ImVec4(0.85f, 0.25f, 0.55f, 1.0f) : ImVec4(0.14f, 0.20f, 0.25f, 1.0f));
            if (ImGui::Button("เพศหญิง", ImVec2(gw, btnH))) g_AuthGender = 0;
            ImGui::PopStyleColor();
        }

        const char* err = g_AuthLocalErr[0] ? g_AuthLocalErr : (auth.errMsg.empty() ? nullptr : auth.errMsg.c_str());
        if (err)
        {
            ImGui::TextColored(ImVec4(0.97f, 0.44f, 0.44f, 1.0f), "%s", err);
        }

        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.06f, 0.68f, 0.48f, 1.0f));
        if (ImGui::Button(isLogin ? "เข้าสู่ระบบ" : "สมัครสมาชิก", ImVec2(fw, btnH * 1.05f)))
        {
            size_t len = strlen(g_AuthPassBuf);
            if (len < 4 || len > 32)
            {
                snprintf(g_AuthLocalErr, sizeof(g_AuthLocalErr), "รหัสผ่านต้องมี 4 - 32 ตัวอักษร");
            }
            else if (!isLogin && strcmp(g_AuthPassBuf, g_AuthPass2Buf) != 0)
            {
                snprintf(g_AuthLocalErr, sizeof(g_AuthLocalErr), "รหัสผ่านทั้งสองช่องไม่ตรงกัน");
            }
            else
            {
                g_AuthLocalErr[0] = '\0';
                if (isLogin) SendAuthLogin(g_AuthPassBuf);
                else SendAuthRegister(static_cast<uint8_t>(g_AuthGender), g_AuthPassBuf);
            }
        }
        ImGui::PopStyleColor();

        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.65f, 0.18f, 0.22f, 0.90f));
        if (ImGui::Button("ออกเกม", ImVec2(fw, btnH * 0.92f)))
        {
            SendAuthQuit();
        }
        ImGui::PopStyleColor();
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

// -------------------------------------------------------------------------
// Render: ATM (Packet 225)
// -------------------------------------------------------------------------
static void RenderAtmUI()
{
    if (!g_AtmOpen) return;

    AtmState atm;
    {
        std::lock_guard<std::mutex> lk(g_Mutex);
        atm = g_Atm;
    }

    ImVec2 disp = ImGui::GetIO().DisplaySize;
    bool kbOpen = (pUI && pUI->keyboard() && pUI->keyboard()->visible());
    float winW = disp.x * 0.60f;
    float winH = kbOpen ? (disp.y * 0.54f) : (disp.y * 0.78f);
    float posY = kbOpen ? (winH * 0.5f + disp.y * 0.02f) : (disp.y * 0.5f);
    float padX = disp.x * 0.018f;
    float padY = disp.y * 0.020f;
    float closeW = disp.x * 0.085f;
    float closeH = disp.y * 0.055f;
    float btnH = disp.y * 0.068f;

    ImGui::SetNextWindowSize(ImVec2(winW, winH), ImGuiCond_Always);
    ImGui::SetNextWindowPos(ImVec2(disp.x * 0.5f, posY), ImGuiCond_Always, ImVec2(0.5f, 0.5f));

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove;
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(0.055f, 0.086f, 0.106f, 0.97f));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.204f, 0.827f, 0.600f, 0.70f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 14.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(padX, padY));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(disp.x * 0.008f, disp.y * 0.012f));

    if (ImGui::Begin("##vf_atm", nullptr, flags))
    {
        if (g_TexAtmBg)
        {
            ImVec2 wp = ImGui::GetWindowPos();
            ImVec2 ws = ImGui::GetWindowSize();
            ImGui::GetWindowDrawList()->AddImage((ImTextureID)g_TexAtmBg, wp, ImVec2(wp.x + ws.x, wp.y + ws.y), ImVec2(0, 0), ImVec2(1, 1), IM_COL32(255, 255, 255, 80));
        }
        ImGui::SetWindowFontScale(GetTargetFontScale(disp.y * 0.025f));
        ImGui::TextColored(ImVec4(0.204f, 0.827f, 0.600f, 1.0f), "VANFESTA ATM  |  %s", atm.username.c_str());
        ImGui::SameLine(winW - closeW - padX);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.22f, 0.25f, 0.95f));
        if (ImGui::Button("ปิด##atm_close", ImVec2(closeW, closeH)))
        {
            g_AtmOpen = false;
            SendAtmClose();
        }
        ImGui::PopStyleColor();

        ImGui::Text("เงินสด: %s   |   ในธนาคาร: %s", FormatMoney(atm.cash).c_str(), FormatMoney(atm.bank).c_str());
        ImGui::Separator();

        float fw = winW - padX * 2.0f;
        float tw = (fw - disp.x * 0.016f) / 3.0f;
        const char* tabs[3] = { "ฝากเงิน", "ถอนเงิน", "โอนเงิน" };
        for (int t = 0; t < 3; ++t)
        {
            if (t > 0) ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, g_AtmTab == t ? ImVec4(0.06f, 0.68f, 0.48f, 1.0f) : ImVec4(0.14f, 0.20f, 0.25f, 1.0f));
            if (ImGui::Button(tabs[t], ImVec2(tw, btnH))) g_AtmTab = t;
            ImGui::PopStyleColor();
        }

        ImGui::Spacing();
        if (g_AtmTab == 2)
        {
            DrawTouchInputBox("##atm_tid", "ID ผู้รับ (แตะเพื่อพิมพ์)", g_AtmTargetBuf, sizeof(g_AtmTargetBuf), "กรอก ID ผู้เล่น...", false, fw);
        }
        DrawTouchInputBox("##atm_amt", "จำนวนเงิน (แตะเพื่อพิมพ์)", g_AtmAmtBuf, sizeof(g_AtmAmtBuf), "กรอกจำนวนเงิน...", false, fw);

        // Quick amounts
        const int32_t quickAmts[4] = { 1000, 5000, 10000, 50000 };
        const char* quickLbls[4] = { "$1K", "$5K", "$10K", "$50K" };
        float qw = (fw - disp.x * 0.024f) * 0.25f;
        for (int q = 0; q < 4; ++q)
        {
            if (q > 0) ImGui::SameLine();
            if (ImGui::Button(quickLbls[q], ImVec2(qw, btnH * 0.85f)))
            {
                snprintf(g_AtmAmtBuf, sizeof(g_AtmAmtBuf), "%d", quickAmts[q]);
            }
        }

        if (!atm.statusMsg.empty())
        {
            ImGui::TextColored(atm.statusOk ? ImVec4(0.20f, 0.83f, 0.60f, 1.0f) : ImVec4(0.97f, 0.44f, 0.44f, 1.0f),
                "%s", atm.statusMsg.c_str());
        }

        ImGui::Spacing();
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.06f, 0.68f, 0.48f, 1.0f));
        if (ImGui::Button("ยืนยันทำรายการ", ImVec2(fw, btnH * 1.05f)))
        {
            int32_t amt = atoi(g_AtmAmtBuf);
            if (amt > 0)
            {
                if (g_AtmTab == 0) SendAtmDeposit(amt);
                else if (g_AtmTab == 1) SendAtmWithdraw(amt);
                else
                {
                    int32_t tid = atoi(g_AtmTargetBuf);
                    SendAtmTransfer(tid, amt);
                }
            }
        }
        ImGui::PopStyleColor();
    }
    ImGui::End();
    ImGui::PopStyleVar(3);
    ImGui::PopStyleColor(2);
}

// -------------------------------------------------------------------------
// Public API
// -------------------------------------------------------------------------
void Initialize()
{
    if (g_Initialized) return;
    g_Initialized = true;
}

void Shutdown()
{
    for (auto& kv : g_TexCache)
    {
        if (kv.second) RwRasterDestroy(kv.second);
    }
    g_TexCache.clear();
    g_TexInvBg = g_TexSpeedoBg = g_TexShopBg = g_TexAuthBg = g_TexAtmBg = nullptr;
    g_TexHudBg = g_TexHudFood = g_TexHudWater = nullptr;
    g_Initialized = false;
}

void OnConnected()
{
    g_ServerAck = false;
    g_LastHelloTick = 0;
}

void OnDisconnected()
{
    std::lock_guard<std::mutex> lk(g_Mutex);
    g_ServerAck = false;
    g_InvOpen = g_ShopOpen = g_AuthOpen = g_AtmOpen = false;
    g_Hud.active = false;
    g_Speedo.active = false;
    g_Prompt.active = false;
}

bool ShouldBlockGameTouch()
{
    return g_InvOpen || g_ShopOpen || g_AuthOpen || g_AtmOpen;
}

bool IsPromptActive()
{
    std::lock_guard<std::mutex> lk(g_Mutex);
    return g_Prompt.active;
}

bool TryTriggerPromptByKey(char keyChar)
{
    std::string k;
    {
        std::lock_guard<std::mutex> lk(g_Mutex);
        if (!g_Prompt.active) return false;
        k = g_Prompt.key;
    }
    if (k.empty()) return false;
    char pk = static_cast<char>(std::toupper(static_cast<unsigned char>(k[0])));
    char tk = static_cast<char>(std::toupper(static_cast<unsigned char>(keyChar)));
    if (pk != tk) return false;

    if (pk == 'N') { SendShopReqOpen(); return true; }
    if (pk == 'Y') { SendAtmReqOpen(); return true; }
    return false;
}

void ToggleInventory()
{
    if (g_AuthOpen) return;
    if (g_ShopOpen)
    {
        g_ShopOpen = false;
        SendShopClose();
        return;
    }
    if (g_AtmOpen)
    {
        g_AtmOpen = false;
        SendAtmClose();
        return;
    }
    if (g_InvOpen)
    {
        g_InvOpen = false;
        g_MoveFromSlot = -1;
        SendInvPacket(INV_C2S_CLOSE);
    }
    else
    {
        SendInvPacket(INV_C2S_REQ_TOGGLE);
    }
}

bool HandleTouch(const ImVec2& pos, int touchType)
{
    ImGuiIO& io = ImGui::GetIO();
    if (touchType == 2) // TOUCH_PUSH
    {
        io.MousePos = pos;
        io.MouseDown[0] = true;
    }
    else if (touchType == 3) // TOUCH_MOVE
    {
        io.MousePos = pos;
    }
    else if (touchType == 1) // TOUCH_POP
    {
        io.MousePos = pos;
        io.MouseDown[0] = false;
    }

    // Tappable 3D Prompt pill when no modal is open
    if (!ShouldBlockGameTouch() && g_PromptVisibleOnScreen)
    {
        if (pos.x >= g_PromptBoxMin.x && pos.x <= g_PromptBoxMax.x &&
            pos.y >= g_PromptBoxMin.y && pos.y <= g_PromptBoxMax.y)
        {
            if (touchType == 1)
            {
                std::string k;
                {
                    std::lock_guard<std::mutex> lk(g_Mutex);
                    k = g_Prompt.key;
                }
                if (!k.empty())
                {
                    char pk = static_cast<char>(std::toupper(static_cast<unsigned char>(k[0])));
                    if (pk == 'N') SendShopReqOpen();
                    else if (pk == 'Y') SendAtmReqOpen();
                }
            }
            return true;
        }
    }

    return ShouldBlockGameTouch();
}

void Render()
{
    EnsureBaseTextures();

    if (pNetGame && pNetGame->GetGameState() == GAMESTATE_CONNECTED && !g_ServerAck)
    {
        uint32_t now = GetTickCount();
        if (now - g_LastHelloTick >= 2000)
        {
            g_LastHelloTick = now;
            SendInvPacket(INV_C2S_HELLO);
        }
    }

    if (g_InvOpen != g_PrevInvOpen)
    {
        g_PrevInvOpen = g_InvOpen;
        if (g_InvOpen)
        {
            g_SelSlot = -1;
            g_MoveFromSlot = -1;
            g_SearchBuf[0] = '\0';
        }
    }

    RenderHudUI();
    RenderSpeedoUI();
    RenderPromptUI();
    RenderInventoryUI();
    RenderShopUI();
    RenderAuthUI();
    RenderAtmUI();
}

bool OnPacketReceived(uint8_t pid, const uint8_t* data, uint32_t length)
{
    if (!data || length < 2) return false;
    RakNet::BitStream bs(const_cast<uint8_t*>(data), length, false);
    uint8_t dummyPid = 0, subId = 0;
    bs.Read(dummyPid);
    bs.Read(subId);

    if (pid == VF_INV_PACKET_ID)
    {
        if (subId == INV_S2C_ACK)
        {
            g_ServerAck = true;
        }
        else if (subId == INV_S2C_OPEN || subId == INV_S2C_SYNC)
        {
            std::lock_guard<std::mutex> lk(g_Mutex);
            g_ServerAck = true;
            for (int i = 0; i < MAX_INV_SLOTS; ++i)
            {
                uint16_t itemId = 0;
                int32_t amt = 0;
                bs.Read(itemId);
                bs.Read(amt);
                g_Slots[i].itemId = itemId;
                g_Slots[i].amount = amt;
            }
            if (subId == INV_S2C_OPEN) g_InvOpen = true;
        }
        else if (subId == INV_S2C_CLOSE)
        {
            g_InvOpen = false;
        }
        else if (subId == INV_S2C_ITEMS)
        {
            uint16_t count = 0;
            if (bs.Read(count))
            {
                std::lock_guard<std::mutex> lk(g_Mutex);
                for (uint16_t k = 0; k < count; ++k)
                {
                    uint16_t id = 0;
                    if (!bs.Read(id)) break;
                    std::string name = ReadStr8(bs);
                    std::string desc = ReadStr8(bs);
                    std::string icon = ReadStr8(bs);
                    g_ItemRegistry[id] = { name, desc, icon };
                }
            }
        }
        return true;
    }

    if (pid == VF_HUD_PACKET_ID)
    {
        std::lock_guard<std::mutex> lk(g_Mutex);
        g_Hud.active = (subId != 0);
        if (g_Hud.active)
        {
            bs.Read(g_Hud.hp);
            bs.Read(g_Hud.armour);
            bs.Read(g_Hud.food);
            bs.Read(g_Hud.water);
        }
        return true;
    }

    if (pid == VF_SPEEDO_PACKET_ID)
    {
        std::lock_guard<std::mutex> lk(g_Mutex);
        g_Speedo.active = (subId != 0);
        if (g_Speedo.active)
        {
            bs.Read(g_Speedo.speed);
            bs.Read(g_Speedo.gear);
            bs.Read(g_Speedo.rpm);
            bs.Read(g_Speedo.fuel);
            bs.Read(g_Speedo.healthPct);
            bs.Read(g_Speedo.flags);
            std::string vn = ReadStr8(bs);
            if (!vn.empty()) g_Speedo.vehName = vn;
        }
        return true;
    }

    if (pid == VF_SHOP_PACKET_ID)
    {
        std::lock_guard<std::mutex> lk(g_Mutex);
        if (subId == SHOP_S2C_OPEN)
        {
            bs.Read(g_Shop.shopId);
            bs.Read(g_Shop.playerCash);
            std::string sn = ReadStr8(bs);
            g_Shop.shopName = sn.empty() ? "Vanfesta Shop" : sn;
            uint16_t count = 0;
            bs.Read(count);
            g_Shop.items.clear();
            for (uint16_t k = 0; k < count; ++k)
            {
                ShopItemEntry e{};
                if (!bs.Read(e.itemId) || !bs.Read(e.price)) break;
                g_Shop.items.push_back(e);
            }
            g_ShopSelIdx = g_Shop.items.empty() ? -1 : 0;
            g_ShopBuyQty = 1;
            g_InvOpen = false;
            g_ShopOpen = true;
        }
        else if (subId == SHOP_S2C_CASH)
        {
            bs.Read(g_Shop.playerCash);
        }
        else if (subId == SHOP_S2C_CLOSE)
        {
            g_ShopOpen = false;
        }
        return true;
    }

    if (pid == VF_AUTH_PACKET_ID)
    {
        std::lock_guard<std::mutex> lk(g_Mutex);
        if (subId == AUTH_S2C_OPEN)
        {
            bs.Read(g_Auth.mode);
            g_Auth.username = ReadStr8(bs);
            g_Auth.errMsg = ReadStr8(bs);
            g_AuthLocalErr[0] = '\0';
            g_AuthOpen = true;
        }
        else if (subId == AUTH_S2C_CLOSE)
        {
            g_AuthOpen = false;
            g_AuthPassBuf[0] = '\0';
            g_AuthPass2Buf[0] = '\0';
            g_AuthLocalErr[0] = '\0';
        }
        return true;
    }

    if (pid == VF_ATM_PACKET_ID)
    {
        std::lock_guard<std::mutex> lk(g_Mutex);
        if (subId == ATM_S2C_OPEN)
        {
            bs.Read(g_Atm.cash);
            bs.Read(g_Atm.bank);
            g_Atm.username = ReadStr8(bs);
            g_Atm.statusMsg.clear();
            g_Atm.statusOk = true;
            g_AtmTab = 0;
            g_AtmAmtBuf[0] = '\0';
            g_AtmTargetBuf[0] = '\0';
            g_AtmOpen = true;
        }
        else if (subId == ATM_S2C_SYNC)
        {
            uint8_t ok = 0;
            bs.Read(g_Atm.cash);
            bs.Read(g_Atm.bank);
            bs.Read(ok);
            g_Atm.statusOk = (ok != 0);
            g_Atm.statusMsg = ReadStr8(bs);
            g_AtmAmtBuf[0] = '\0';
        }
        else if (subId == ATM_S2C_CLOSE)
        {
            g_AtmOpen = false;
        }
        return true;
    }

    if (pid == VF_PROMPT_PACKET_ID)
    {
        std::lock_guard<std::mutex> lk(g_Mutex);
        g_Prompt.active = (subId != 0);
        if (g_Prompt.active)
        {
            bs.Read(g_Prompt.wx);
            bs.Read(g_Prompt.wy);
            bs.Read(g_Prompt.wz);
            g_Prompt.key   = ReadStr8(bs);
            g_Prompt.title = ReadStr8(bs);
            g_Prompt.hint  = ReadStr8(bs);
        }
        return true;
    }

    return false;
}

} // namespace VanfestaUI

