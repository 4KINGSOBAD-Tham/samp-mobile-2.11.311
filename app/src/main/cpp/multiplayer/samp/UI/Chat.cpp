#include "Chat.h"
#include "samp/GUI/gui.h"
#include "samp/main.h"
#include "samp/Multiplayer/Multiplayer.h"
#include "samp/Network/Network.h"
#include "samp/Settings/Settings.h"
#include "samp/Utils/JNIUtil.h"
#include "samp/UI/PlayerTags.h"

extern UI* pUI;
extern CGame* pGame;
extern CNetGame* pNetGame;
extern CSettings* pSettings;
extern CJavaWrapper* pJavaWrapper;

Chat* pChat = nullptr;

Chat::Chat()
        : ListBox(), m_showingChat(true)
{
    pChat = this;
}

void Chat::addMessage(const std::string& message, const ImColor& color)
{
    if (!m_showingChat) return;

    float maxWidth = UISettings::m_chatSize.x - 10.0f;
    float charWidth = 7.0f;

    std::string line;
    std::string word;
    for (size_t i = 0; i <= message.size(); i++)
    {
        char c = (i < message.size()) ? message[i] : ' ';
        if (c == ' ' || c == '\n')
        {
            if ((line.size() + word.size()) * charWidth > maxWidth)
            {
                MessageItem* item = new MessageItem(line, color);
                this->addItem(item);
                line = word + " ";
            }
            else
            {
                line += word + " ";
            }

            word.clear();

            if (c == '\n')
            {
                MessageItem* item = new MessageItem(line, color);
                this->addItem(item);
                line.clear();
            }
        }
        else
        {
            word += c;
        }
    }

    if (!line.empty())
    {
        MessageItem* item = new MessageItem(line, color);
        this->addItem(item);
    }

    while (this->itemsCount() > UISettings::chatMaxMessages())
        this->removeItem(0);

    this->setScrollY(1.0f);
}

void Chat::addChatMessage(const std::string& message, const std::string& nick, const ImColor& nick_color)
{
    if (!m_showingChat) return;

    float nickWidth = nick.size() * 7.0f;
    float maxWidth = UISettings::m_chatSize.x - 10.0f - nickWidth;
    float charWidth = 7.0f;

    std::string line;
    std::string word;
    for (size_t i = 0; i <= message.size(); i++)
    {
        char c = (i < message.size()) ? message[i] : ' ';
        if (c == ' ' || c == '\n')
        {
            if ((line.size() + word.size()) * charWidth > maxWidth)
            {
                PlayerMessageItem* item = new PlayerMessageItem(line, nick, nick_color);
                this->addItem(item);
                line = word + " ";
            }
            else
            {
                line += word + " ";
            }

            word.clear();

            if (c == '\n')
            {
                PlayerMessageItem* item = new PlayerMessageItem(line, nick, nick_color);
                this->addItem(item);
                line.clear();
            }
        }
        else
        {
            word += c;
        }
    }

    if (!line.empty())
    {
        PlayerMessageItem* item = new PlayerMessageItem(line, nick, nick_color);
        this->addItem(item);
    }

    while (this->itemsCount() > UISettings::chatMaxMessages())
        this->removeItem(0);

    this->setScrollY(1.0f);
}

void Chat::addInfoMessage(const std::string& format, ...)
{
    char tmp_buf[512];
    va_list args;
    va_start(args, format);
    vsprintf(tmp_buf, format.c_str(), args);
    va_end(args);

    addMessage(std::string(tmp_buf), ImColor(0x00, 0xc8, 0xc8));
}

void Chat::addDebugMessage(const std::string& format, ...)
{
    char tmp_buf[512];
    va_list args;
    va_start(args, format);
    vsprintf(tmp_buf, format.c_str(), args);
    va_end(args);

    addMessage(std::string(tmp_buf), ImColor(0xbe, 0xbe, 0xbe));
}

void Chat::addClientMessage(const std::string& message, const ImColor& color)
{
    addMessage(message, color);
}

void Chat::touchPopEvent()
{
    if (pUI && pUI->playertablist() && pUI->playertablist()->visible()) return;
    pUI->keyboard()->show(this);
}

void Chat::keyboardEvent(const std::string& input)
{
    if (input.empty() || !pNetGame) return;

    if (input[0] == '/')
    {
        if (!commandClient(input))
            pNetGame->SendChatCommand(input.c_str());
    }
    else
        pNetGame->SendChatMessage(input.c_str());
}

bool Chat::commandClient(const std::string& command)
{
    if (command == "/chat")
    {
        if (pChat) pChat->toggleVisibility();
        return true;
    }

    return false;
}

void Chat::draw(ImGuiRenderer* renderer)
{
    if (!m_showingChat) return;

    bool inVeh = (pGame && pGame->FindPlayerPed() && pGame->FindPlayerPed()->m_pPed && pGame->FindPlayerPed()->m_pPed->IsInVehicle());
    ImVec2 targetChatPos = inVeh
        ? UISettings::chatPos()
        : ImVec2(UISettings::buttonPanelPos().x + 12.0f, UISettings::chatPos().y * 0.35f);
    ImVec2 targetBtnPos = inVeh
        ? UISettings::buttonPanelPos()
        : ImVec2(targetChatPos.x, targetChatPos.y + size().y + 12.0f);

    if (position().x != targetChatPos.x || position().y != targetChatPos.y)
    {
        setPosition(targetChatPos);
    }
    if (pUI && pUI->buttonpanel())
    {
        ImVec2 bp = pUI->buttonpanel()->position();
        if (bp.x != targetBtnPos.x || bp.y != targetBtnPos.y)
        {
            pUI->buttonpanel()->setPosition(targetBtnPos);
        }
    }

    ImVec2 pos = absolutePosition();
    ImVec2 sz = size();
    ImVec2 pMin(pos.x - 10.0f, pos.y - 6.0f);
    ImVec2 pMax(pos.x + sz.x + 10.0f, pos.y + sz.y + 6.0f);

    renderer->drawRect(pMin, pMax, ImColor(12, 14, 18, 145), true, 10.0f, 0.0f);
    renderer->drawRect(pMin, pMax, ImColor(245, 196, 81, 110), false, 10.0f, 1.5f);
    renderer->drawRect(
        ImVec2(pMin.x + 1.0f, pMin.y + 8.0f),
        ImVec2(pMin.x + 4.0f, pMax.y - 8.0f),
        ImColor(245, 196, 81, 220),
        true,
        2.0f,
        0.0f
    );

    ListBox::draw(renderer);
}

void Chat::activateEvent(bool active)
{
    this->setScrollable(active);
}
