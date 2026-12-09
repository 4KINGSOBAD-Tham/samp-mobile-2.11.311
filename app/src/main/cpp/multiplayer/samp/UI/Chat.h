#pragma once

#include <list>
#include "samp/GUI/gui.h"

class Chat : public ListBox
{
public:
    Chat();

    void addChatMessage(const std::string& message, const std::string& nick, const ImColor& nick_color);
    void addInfoMessage(const std::string& format, ...);
    void addDebugMessage(const std::string& format, ...);
    void addClientMessage(const std::string& message, const ImColor& color);

    virtual void draw(ImGuiRenderer* renderer) override;

    virtual void activateEvent(bool active) override;
    virtual void touchPopEvent() override;
    virtual void keyboardEvent(const std::string& input) override;

    [[maybe_unused]] static bool commandClient(const std::string& command);

    static std::string sDevTagNick;

    void toggleVisibility() { m_showingChat = !m_showingChat; }
    bool isVisible() const { return m_showingChat; }

private:
    void addMessage(const std::string& messsage, const ImColor& color = ImColor(1.0f, 1.0f, 1.0f));
    void addPlayerMessage(const std::string& message, const std::string& nick, const ImColor& nick_color);

    bool m_showingChat = true;

    static void drawLinePill(ImGuiRenderer* renderer, float xMin, float yMin, float xMax, float yMax)
    {
        if (xMax <= xMin || yMax <= yMin) return;
        ImVec2 pMin(xMin, yMin);
        ImVec2 pMax(xMax, yMax);
        float radius = (yMax - yMin) * 0.45f;
        if (radius > 12.0f) radius = 12.0f;
        if (radius < 8.0f) radius = 8.0f;
        renderer->drawRect(pMin, pMax, ImColor(12, 14, 18, 150), true, radius, 0.0f);
        renderer->drawRect(pMin, pMax, ImColor(245, 196, 81, 95), false, radius, 1.0f);
        renderer->drawRect(
            ImVec2(pMin.x + 2.0f, pMin.y + 4.0f),
            ImVec2(pMin.x + 4.5f, pMax.y - 4.0f),
            ImColor(245, 196, 81, 220),
            true,
            1.5f,
            0.0f
        );
    }

    class MessageItem : public ListBoxItem
    {
    public:
        MessageItem(const std::string& message, const ImColor& color)
        {
            m_text = new Label(message, color, true, UISettings::fontSize() / 2);
            this->addChild(m_text);
        }

        void performLayout() override
        {
            m_text->performLayout();
            m_text->setPosition(ImVec2(8.0f, (height() - m_text->height()) / 2));
        }

        void draw(ImGuiRenderer* renderer) override
        {
            ImVec2 pos = m_text->absolutePosition();
            ImVec2 sz = m_text->size();
            if (sz.x > 1.0f) {
                drawLinePill(renderer, pos.x - 8.0f, pos.y - 0.5f, pos.x + sz.x + 10.0f, pos.y + sz.y + 0.5f);
            }
            ListBoxItem::draw(renderer);
        }

    private:
        Label* m_text;
    };

    class PlayerMessageItem : public ListBoxItem
    {
    public:
        PlayerMessageItem(const std::string& message, const std::string& nick, const ImColor& nick_color)
        {
            m_nick = new Label(nick, nick_color, true, UISettings::fontSize() / 2);
            m_text = new Label(": " + message, ImColor(1.0f, 1.0f, 1.0f), true, UISettings::fontSize() / 2);
            this->addChild(m_nick);
            this->addChild(m_text);
        }

        void performLayout() override
        {
            m_nick->performLayout();
            m_nick->setPosition(ImVec2(8.0f, (height() - m_nick->height()) / 2));

            m_text->performLayout();
            m_text->setPosition(ImVec2(m_nick->position().x + m_nick->width(), (height() - m_text->height()) / 2));
        }

        void draw(ImGuiRenderer* renderer) override
        {
            ImVec2 nPos = m_nick->absolutePosition();
            ImVec2 tPos = m_text->absolutePosition();
            ImVec2 tSz = m_text->size();
            float yMin = (nPos.y < tPos.y) ? nPos.y : tPos.y;
            float yMax = (nPos.y + m_nick->height() > tPos.y + tSz.y) ? (nPos.y + m_nick->height()) : (tPos.y + tSz.y);
            drawLinePill(renderer, nPos.x - 8.0f, yMin - 0.5f, tPos.x + tSz.x + 10.0f, yMax + 0.5f);
            ListBoxItem::draw(renderer);
        }

    private:
        Label* m_nick;
        Label* m_text;
    };
};
