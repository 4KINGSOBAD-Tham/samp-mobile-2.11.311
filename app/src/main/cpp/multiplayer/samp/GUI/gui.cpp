#include "samp/main.h"
#include "samp/Multiplayer/Multiplayer.h"
#include "samp/Network/Network.h"
#include "samp/Network/LocalPlayer.h"
#include "gui.h"
#include "samp/UI/PlayerTags.h"
#include "samp/Network/Pools/PlayerBubblePool.h"
#include "gta-reversed/extensions/str_obfuscator.h"
// voice
#include "samp/Voice/Plugin.h"
#include "samp/Voice/MicroIcon.h"
#include "samp/Voice/SpeakerList.h"
#include "samp/Voice/Network.h"

#include "samp/GUI/widgets/Voicebutton.h"
#include "gta-reversed/game_sa/Textures/TextureDatabaseRuntime.h"
#include "gta-reversed/game_sa/Streaming.h"
#include "gta-reversed/game_sa/Pools.h"
#include "samp/Multiplayer/CGPS.h"
#include "samp/Utils/JNIUtil.h"
#include "samp/Vanfesta/VanfestaUI.h"
#include "gta-reversed/game_sa/Widgets/TouchInterface.h"

extern GPS* pGPS;

extern CGame* pGame;
extern CNetGame* pNetGame;
extern CPlayerTags* pPlayerTags;
extern UI* pUI;
extern CJavaWrapper* pJavaWrapper;

UI::UI(const ImVec2& display_size, const std::string& font_path)
        : Widget(), ImGuiWrapper(display_size, font_path)
{
    UISettings::Initialize(display_size);
    this->setFixedSize(display_size);
}

bool UI::initialize()
{
    if (!ImGuiWrapper::initialize()) return false;

    m_splashScreen = new SplashScreen();
    this->addChild(m_splashScreen);
    m_splashScreen->setFixedSize(size());
    m_splashScreen->setPosition(ImVec2(0.0f, 0.0f));
    m_splashScreen->setVisible(true);

    m_chat = new Chat();
    this->addChild(m_chat);
    m_chat->setFixedSize(UISettings::chatSize());
    m_chat->setPosition(UISettings::chatPos());
    m_chat->setItemSize(UISettings::chatItemSize());
    m_chat->setVisible(false);

    m_buttonPanel = new ButtonPanel();
    this->addChild(m_buttonPanel);
    m_buttonPanel->setFixedSize(UISettings::buttonPanelSize());
    m_buttonPanel->setPosition(UISettings::buttonPanelPos());
    m_buttonPanel->setVisible(false);

    m_voiceButton = new VoiceButton();
    this->addChild(m_voiceButton);
    m_voiceButton->setFixedSize(UISettings::buttonVoiceSize());
    m_voiceButton->setPosition(UISettings::buttonVoicePos());
    m_voiceButton->setVisible(false);

    m_spawn = new Spawn();
    this->addChild(m_spawn);
    m_spawn->setFixedSize(UISettings::spawnSize());
    m_spawn->setPosition(UISettings::spawnPos());
    m_spawn->setVisible(false);

    m_dialog = new Dialog();
    this->addChild(m_dialog);
    m_dialog->setVisible(false);
    m_dialog->setMinSize(UISettings::dialogMinSize());
    m_dialog->setMaxSize(UISettings::dialogMaxSize());

    m_keyboard = new Keyboard();
    this->addChild(m_keyboard);
    m_keyboard->setFixedSize(UISettings::keyboardSize());
    m_keyboard->setPosition(UISettings::keyboardPos());
    m_keyboard->setVisible(false);

    m_playerTabList = new PlayerTabList();
    this->addChild(m_playerTabList);
    m_playerTabList->setMinSize(UISettings::dialogMinSize());
    m_playerTabList->setMaxSize(UISettings::dialogMaxSize());
    m_playerTabList->setVisible(false);

    label = new Label(" ", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);
    pUI->addChild(label);

    label2 = new Label(" ", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);
    pUI->addChild(label2);

    label3 = new Label(" ", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);
    pUI->addChild(label3);

    label4 = new Label(" ", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);
    pUI->addChild(label4);

    // mem
    Label* d_label1;

    d_label1 = new Label(cryptor::create("SAMPMOBILE| ARM64 build SA 2.11.311").decrypt(), ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 3);
    this->addChild(d_label1);
    d_label1->setPosition(ImVec2(3.0, 3.0));


    // ==== version ==== //
    //d_label = new Label("", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);
    //this->addChild(d_label);
    // d_label->setPosition(ImVec2(3.0, 55.0));

    VanfestaUI::Initialize();
    return true;
}

void UI::render()
{
    ImGuiWrapper::render();

    renderDebug();

    ShowSpeed();

    ProcessPushedTextdraws();

    if (m_bNeedClearMousePos) {
        ImGuiIO& io = ImGui::GetIO();
        io.MousePos = ImVec2(-1, -1);
        m_bNeedClearMousePos = false;
    }
}

void UI::shutdown()
{
    VanfestaUI::Shutdown();
    ImGuiWrapper::shutdown();
}

void UI::drawList()
{
    if (!visible()) return;

    /*Label* label;
    label = new Label("1.0.11", ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);
    label->setPosition(ImVec2(0.0, 0.0));
    this->addChild(label);*/

    if (pPlayerTags) pPlayerTags->Render(renderer());
    if (pNetGame && pNetGame->GetTextLabelPool()) pNetGame->GetTextLabelPool()->Render(renderer());

    if (CTouchInterface::m_pWidgets && pNetGame)
    {
        static const int kBtnIds[] = {
            WidgetIDs::WIDGET_ENTER_CAR,
            WidgetIDs::WIDGET_ATTACK,
            WidgetIDs::WIDGET_ACCELERATE,
            WidgetIDs::WIDGET_BRAKE,
            WidgetIDs::WIDGET_HANDBRAKE,
            WidgetIDs::WIDGET_HORN,
            WidgetIDs::WIDGET_CAM_TOGGLE,
            WidgetIDs::WIDGET_NITRO,
            WidgetIDs::WIDGET_SPRINT,
            WidgetIDs::WIDGET_BUTTON_SPRINT,
            WidgetIDs::WIDGET_BUTTON_CROUCH,
            WidgetIDs::WIDGET_BUTTON_DIVE,
            WidgetIDs::WIDGET_BUTTON_SWIM
        };
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        ImVec2 disp = ImGui::GetIO().DisplaySize;
        if (dl && disp.x > 0.0f && disp.y > 0.0f)
        {
            ImVec2 drawnCenters[16];
            int drawnCount = 0;

            for (int id : kBtnIds)
            {
                CWidgetGta* w = CTouchInterface::m_pWidgets[id];
                if (!w) continue;
                if (!w->m_bEnabled || w->m_fOriginY < 0.0f || w->m_fOriginY > 5000.0f)
                    continue;

                float cx = 0.0f, cy = 0.0f, r = 0.0f;
                const CRect* rects[2] = { &w->m_RectScreen, &w->m_RectPaddedScreen };
                for (int ri = 0; ri < 2 && r <= 0.0f; ++ri)
                {
                    const CRect* rect = rects[ri];
                    float wVal = fabsf(rect->right - rect->left);
                    float hVal = fabsf(rect->bottom - rect->top);
                    if (wVal >= 10.0f && hVal >= 10.0f && wVal <= 600.0f && hVal <= 600.0f)
                    {
                        cx = (rect->left + rect->right) * 0.5f;
                        cy = (rect->top + rect->bottom) * 0.5f;
                        r = fminf(wVal, hVal) * 0.5f;
                    }
                    else if (wVal > 0.01f && hVal > 0.01f && wVal <= 1.0f && hVal <= 1.0f)
                    {
                        cx = (rect->left + rect->right) * 0.5f * disp.x;
                        cy = (rect->top + rect->bottom) * 0.5f * disp.y;
                        r = fminf(wVal * disp.x, hVal * disp.y) * 0.5f;
                    }
                }

                if (r <= 0.0f && w->m_fOriginX > 0.0f && w->m_fScaleX > 0.0f && w->m_fScaleY > 0.0f)
                {
                    if (w->m_fOriginX <= 1.0f && w->m_fOriginY <= 1.0f && w->m_fScaleX <= 1.0f)
                    {
                        cx = w->m_fOriginX * disp.x;
                        cy = w->m_fOriginY * disp.y;
                        r = fminf(w->m_fScaleX * disp.x, w->m_fScaleY * disp.y);
                    }
                    else if (w->m_fOriginX < disp.x && w->m_fOriginY < disp.y && w->m_fScaleX <= 300.0f)
                    {
                        cx = w->m_fOriginX;
                        cy = w->m_fOriginY;
                        r = fminf(w->m_fScaleX, w->m_fScaleY);
                    }
                }

                if (r >= 8.0f && r <= 250.0f && cx > 0.0f && cx < disp.x && cy > 0.0f && cy < disp.y)
                {
                    bool alreadyDrawn = false;
                    for (int di = 0; di < drawnCount; ++di)
                    {
                        if (fabsf(drawnCenters[di].x - cx) < 15.0f && fabsf(drawnCenters[di].y - cy) < 15.0f)
                        {
                            alreadyDrawn = true;
                            break;
                        }
                    }
                    if (alreadyDrawn) continue;
                    if (drawnCount < 16) drawnCenters[drawnCount++] = ImVec2(cx, cy);

                    dl->AddCircleFilled(ImVec2(cx, cy), r, IM_COL32(12, 15, 22, 45), 36);
                    dl->AddCircle(ImVec2(cx, cy), r, IM_COL32(255, 255, 255, 130), 36, 2.0f);
                }
            }
        }
    }
    //if (pNetGame && pNetGame->GetPlayerBubblePool()) pNetGame->GetPlayerBubblePool()->Render(renderer());

    if (pGPS) pGPS->DoPathDraw();

    for (const auto& renderCallback : CVoiceRender::renderCallbacks) {
        if (renderCallback != nullptr) {
            renderCallback();
        }
    }

    // 4 KINGS Quick Action Pills (N, กระเป๋า, ตั้งค่า) under top-right HUD
    if (pNetGame && pNetGame->GetGameState() == GAMESTATE_CONNECTED && (!pGame || !pGame->IsGamePaused()))
    {
        ImDrawList* dl = ImGui::GetBackgroundDrawList();
        ImVec2 disp = ImGui::GetIO().DisplaySize;
        ImFont* font = ImGui::GetFont();
        if (dl && font && disp.x > 0.0f && disp.y > 0.0f)
        {
            const float fontSize = fmaxf(14.0f, disp.y * 0.022f);
            const float btnH = fmaxf(30.0f, disp.y * 0.048f);
            const float padX = btnH * 0.45f;
            const float gap = disp.x * 0.007f;
            const float rightEdge = disp.x - disp.x * 0.014f;
            const float topY = disp.y * 0.145f;

            const char* labels[3] = { "N", "กระเป๋า", "ตั้งค่า" };
            float widths[3];
            for (int i = 0; i < 3; ++i)
            {
                ImVec2 ts = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, labels[i]);
                widths[i] = fmaxf(btnH * 1.15f, ts.x + padX * 2.0f);
            }

            float curRight = rightEdge;
            for (int i = 2; i >= 0; --i)
            {
                ImVec2 bMin(curRight - widths[i], topY);
                ImVec2 bMax(curRight, topY + btnH);

                // Dark obsidian glass + 4 KINGS gold accent border
                dl->AddRectFilled(ImVec2(bMin.x, bMin.y + 2.0f), ImVec2(bMax.x, bMax.y + 2.0f), IM_COL32(0, 0, 0, 110), 9.0f);
                dl->AddRectFilled(bMin, bMax, IM_COL32(14, 18, 26, 210), 9.0f);
                dl->AddRect(bMin, bMax, IM_COL32(212, 175, 55, 200), 9.0f, 0, 1.5f);

                ImVec2 ts = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, labels[i]);
                ImVec2 tPos(bMin.x + (widths[i] - ts.x) * 0.5f, bMin.y + (btnH - ts.y) * 0.5f);
                dl->AddText(font, fontSize, ImVec2(tPos.x + 1.0f, tPos.y + 1.0f), IM_COL32(0, 0, 0, 190), labels[i]);
                dl->AddText(font, fontSize, tPos, (i == 0) ? IM_COL32(255, 215, 100, 255) : IM_COL32(245, 247, 250, 255), labels[i]);

                curRight = bMin.x - gap;
            }
        }
    }

    draw(renderer());

    VanfestaUI::Render();

    if (pNetGame && pNetGame->GetMenuPool())
        pNetGame->GetMenuPool()->Render(renderer());
}

void UI::touchEvent(const ImVec2& pos, TouchType type)
{
    /*
        � ������� ����������
        1 - ����������
        2 - ������
        3 - ���
    */

    if (m_keyboard->visible() && m_keyboard->contains(pos))
    {
        m_keyboard->touchEvent(pos, type);
        return;
    }

    if (m_dialog->visible() && m_dialog->contains(pos))
    {
        m_dialog->touchEvent(pos, type);
        return;
    }

    {
        int rawTouchType = (type == TouchType::pop) ? 1 : ((type == TouchType::push) ? 2 : 3);
        if (VanfestaUI::HandleTouch(pos, rawTouchType))
        {
            if (type == TouchType::pop) m_bNeedClearMousePos = true;
            return;
        }
    }

    if (pNetGame && pNetGame->GetGameState() == GAMESTATE_CONNECTED && (!pGame || !pGame->IsGamePaused()))
    {
        ImVec2 disp = ImGui::GetIO().DisplaySize;
        ImFont* font = ImGui::GetFont();
        if (font && disp.x > 0.0f && disp.y > 0.0f)
        {
            const float fontSize = fmaxf(14.0f, disp.y * 0.022f);
            const float btnH = fmaxf(30.0f, disp.y * 0.048f);
            const float padX = btnH * 0.45f;
            const float gap = disp.x * 0.007f;
            const float rightEdge = disp.x - disp.x * 0.014f;
            const float topY = disp.y * 0.145f;

            const char* labels[3] = { "N", "กระเป๋า", "ตั้งค่า" };
            float widths[3];
            for (int i = 0; i < 3; ++i)
            {
                ImVec2 ts = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, labels[i]);
                widths[i] = fmaxf(btnH * 1.15f, ts.x + padX * 2.0f);
            }

            float curRight = rightEdge;
            for (int i = 2; i >= 0; --i)
            {
                ImVec2 bMin(curRight - widths[i], topY);
                ImVec2 bMax(curRight, topY + btnH);
                if (pos.x >= bMin.x && pos.x <= bMax.x && pos.y >= bMin.y && pos.y <= bMax.y)
                {
                    if (type == TouchType::pop)
                    {
                        if (i == 0) {
                            if (!VanfestaUI::TryTriggerPromptByKey('N'))
                                LocalPlayerKeys.bKeys[ePadKeys::KEY_NO] = true;
                        } else if (i == 1) {
                            VanfestaUI::ToggleInventory();
                        } else if (i == 2) {
                            extern void OpenMobilePauseMenu();
                            OpenMobilePauseMenu();
                        }
                    }
                    return;
                }
                curRight = bMin.x - gap;
            }
        }
    }

    Widget::touchEvent(pos, type);
}

enum eTouchType
{
    TOUCH_POP = 1,
    TOUCH_PUSH = 2,
    TOUCH_MOVE = 3
};

bool UI::OnTouchEvent(int type, bool multi, int x, int y)
{
    ImGuiIO& io = ImGui::GetIO();

    /*
    switch (type)
    {
    case 1://TOUCH_PUSH:
        io.MousePos = ImVec2(x, y);
        io.MouseDown[0] = true;
        MyLog2("TOUCH_PUSH");
        break;

    case 2://TOUCH_POP:
        io.MouseDown[0] = false;
        m_bNeedClearMousePos = true;
        MyLog2("TOUCH_POP");
        break;

    case 3://TOUCH_MOVE:
        io.MousePos = ImVec2(x, y);
        MyLog2("TOUCH_MOVE");
        break;
    }*/
    VoiceButton* vbutton = pUI->voicebutton();
    switch (type)
    {
        case TOUCH_PUSH:
            io.MousePos = ImVec2(x, y);
            io.MouseDown[0] = true;
            break;

        case TOUCH_POP:
            io.MouseDown[0] = false;
            m_bNeedClearMousePos = true;
            break;

        case TOUCH_MOVE:
            io.MousePos = ImVec2(x, y);
            //if (vbutton->countdown > 50) vbutton->countdown = 20;
            break;
    }

    if (pNetGame && pNetGame->GetMenuPool() && pNetGame->GetMenuPool()->OnTouchEvent(type, x, y))
        return true;

    VanfestaUI::Initialize();
    return true;
}

#include "samp/Settings/Settings.h"
extern CGame *pGame;
extern CSettings* pSettings;
void UI::renderDebug()
{
    if(pSettings)
    {
        if(!pSettings->Get().iFPSCounter) return;

        char szStr[30];
        char szStrMem[64];
        char szStrPos[64];

        ImVec2 pos = ImVec2(pUI->ScaleX(40.0f), pUI->ScaleY(540.0f));

        static float fps = 120.f;
        static auto lastTick = CTimer::m_snTimeInMillisecondsNonClipped;
        if(CTimer::m_snTimeInMillisecondsNonClipped - lastTick > 500) {
            lastTick = CTimer::m_snTimeInMillisecondsNonClipped;
            fps = std::clamp(CTimer::game_FPS, 10.f, (float) 120);
        }
        snprintf(&szStr[0], sizeof(szStr), "FPS: %.0f", fps);

        label->setText(&szStr[0]);
        label->setPosition(pos);

    }



    /*auto &msUsed = CStreaming::ms_memoryUsed;
    auto &msAvailable = CStreaming::ms_memoryAvailable;

    struct mallinfo memInfo = mallinfo();
    int totalAllocatedMB  = memInfo.uordblks / (1024 * 1024);

    snprintf(&szStrMem[0], sizeof(szStrMem), "MEM: %d mb (stream %d/%d) (Tex %d MB)",
             totalAllocatedMB,
             msUsed / (1024 * 1024),
             msAvailable / (1024 * 1024),
             TextureDatabaseRuntime::storedTexels / (1024 * 1024)
    );

    if (totalAllocatedMB >= 600)
    {
        CStreaming::MakeSpaceFor(500);
    }

    pos = ImVec2(pUI->ScaleX(40.0f), pUI->ScaleY(1080.0f - UISettings::fontSize() * 4));

    label2->setText(&szStrMem[0]);
    label2->setPosition(pos); */

    /*auto &msUsed = CStreaming::ms_memoryUsed;
    auto &msAvailable = CStreaming::ms_memoryAvailable;

    struct mallinfo memInfo = mallinfo();
    int totalAllocatedMB  = memInfo.uordblks / (1024 * 1024);

    snprintf(&szStrMem[0], sizeof(szStrMem), "MEM: %d mb (stream %d/%d) (Tex %d MB)",
             totalAllocatedMB,
             msUsed / (1024 * 1024),
             msAvailable / (1024 * 1024),
             TextureDatabaseRuntime::storedTexels / (1024 * 1024)
    );

    pos = ImVec2(pUI->ScaleX(40.0f), pUI->ScaleY(1080.0f - UISettings::fontSize() * 9));

    label2->setText(&szStrMem[0]);
    label2->setPosition(pos);

    if (pGame->FindPlayerPed()->m_pPed)
    {
        snprintf(&szStrPos[0], sizeof(szStrPos), "POS: %.2f, %.2f, %.2f", pGame->FindPlayerPed()->m_pPed->m_matrix->m_pos.x, pGame->FindPlayerPed()->m_pPed->m_matrix->m_pos.y, pGame->FindPlayerPed()->m_pPed->m_matrix->m_pos.z);
        pos = ImVec2(pUI->ScaleX(40.0f), pUI->ScaleY(1080.0f - UISettings::fontSize() * 8));
        label3->setText(&szStrPos[0]);
        label3->setPosition(pos);
    }
    //Log("pools = %d mem = %d", GetPedPoolGta()->GetNoOfUsedSpaces(), totalAllocatedMB);
    char debugPools[250];
    snprintf(&debugPools[0], sizeof(debugPools), "NSingle: %d; NDouble: %d; Peds: %d; Veh's: %d; Obj: %d; EntryInf: %d; Dummies: %d, Buildings: %d",
             GetPtrNodeSingleLinkPool()->GetNoOfUsedSpaces(),
             GetPtrNodeDoubleLinkPool()->GetNoOfUsedSpaces(),
             GetPedPoolGta()->GetNoOfUsedSpaces(),
             GetVehiclePoolGta()->GetNoOfUsedSpaces(),
             GetObjectPoolGta()->GetNoOfUsedSpaces(),
             GetEntryInfoNodePool()->GetNoOfUsedSpaces(),
             GetDummyPool()->GetNoOfUsedSpaces(),
             GetBuildingPool()->GetNoOfUsedSpaces()
             );

    pos = ImVec2(pUI->ScaleX(40.0f), pUI->ScaleY(1080.0f - UISettings::fontSize() * 1));

    label4->setText(&debugPools[0]);
    label4->setPosition(pos);*/
}

void UI::PushToBufferedQueueTextDrawPressed(uint16_t textdrawId)
{
    BUFFERED_COMMAND_TEXTDRAW* pCmd = m_BufferedCommandTextdraws.WriteLock();

    pCmd->textdrawId = textdrawId;

    m_BufferedCommandTextdraws.WriteUnlock();
}

void UI::ProcessPushedTextdraws()
{
    BUFFERED_COMMAND_TEXTDRAW* pCmd = nullptr;
    while (pCmd = m_BufferedCommandTextdraws.ReadLock())
    {
        RakNet::BitStream bs;
        bs.Write(pCmd->textdrawId);
        pNetGame->GetRakClient()->RPC(&RPC_ClickTextDraw, &bs, HIGH_PRIORITY, RELIABLE_SEQUENCED, 0, false, UNASSIGNED_NETWORK_ID, 0);
        m_BufferedCommandTextdraws.ReadUnlock();
    }
}

void UI::SetEat(float eate){
    eat = static_cast<int>(eate);
}
void UI::SetDrink(float drinke){
    drink = static_cast<int>(drinke);
}

void UI::SetBankMoney(uint32_t bank)
{
    bankMoney = bank;
    FLog("SetBankMoney: %u", bankMoney);
}

int UI::GetEat(){
    return eat;
}

int UI::GetDrink(){
    return drink;
}
int UI::GetBankMoney(){
    return bankMoney;
}

void UI::ShowSpeed(){
    if (!pJavaWrapper) return;
    pJavaWrapper->HideSpeed();
}

