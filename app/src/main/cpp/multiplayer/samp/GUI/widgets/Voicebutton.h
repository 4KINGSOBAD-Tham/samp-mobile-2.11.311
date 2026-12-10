#pragma once
#include "samp/Multiplayer/Multiplayer.h"
#include "samp/Multiplayer/Util.h"

#include "samp/main.h"

#include "samp/Settings/Settings.h"
#include "samp/Utils/CUtil.h"


extern CSettings* pSettings;

class VoiceButton : public Button
{
public:
	VoiceButton() : Button("TALK", UISettings::fontSize() / 2) {
		m_recording = false;
		/* 5:3 aspect ratio */
		//m_texture_micro_on = (RwTexture*)CUtil::LoadTextureFromDB("samp", "icon_micro_on");
		//m_texture_micro_off = (RwTexture*)CUtil::LoadTextureFromDB("samp", "icon_micro_off");
		m_texture_micro_on = (RwTexture*)CUtil::LoadTextureFromDB("samp", "micro_active"); //default
		//if (Server == 40) m_texture_micro_on = (RwTexture*)CUtil::LoadTextureFromDB("samp", "voiceactive");
		//if (Server == 40) m_texture_micro_off = (RwTexture*)CUtil::LoadTextureFromDB("samp", "voicepassive");
		m_texture_micro_off = (RwTexture*)CUtil::LoadTextureFromDB("samp", "micro_passive"); //default
		//if (Server == 13) m_texture_micro_off = (RwTexture*)CUtil::LoadTextureFromDB("samp", "icon_micro_on");
		//if (Server == 13) m_texture_micro_on = (RwTexture*)CUtil::LoadTextureFromDB("samp", "icon_micro_off");
	}

	virtual void draw(ImGuiRenderer* renderer) override
	{
		if(!pSettings->Get().bVoiceChatEnable) return;

		if (countdown > 0 && recording() == 1) countdown--;
		if (countdown == 0 && recording() == 1) setRecording(0);
		RwTexture* tex = recording() ? m_texture_micro_on : m_texture_micro_off;
		if (tex && tex->raster) {
			renderer->drawImage(absolutePosition(), absolutePosition() + size(), tex->raster);
		} else {
			ImDrawList* dl = ImGui::GetBackgroundDrawList();
			if (dl) {
				ImVec2 p0 = absolutePosition();
				ImVec2 sz = size();
				ImVec2 c(p0.x + sz.x * 0.5f, p0.y + sz.y * 0.5f);
				float r = (sz.x < sz.y ? sz.x : sz.y) * 0.45f;
				ImU32 fill = recording() ? IM_COL32(220, 40, 40, 175) : IM_COL32(15, 18, 26, 155);
				ImU32 border = recording() ? IM_COL32(255, 90, 90, 240) : IM_COL32(255, 255, 255, 190);
				dl->AddCircleFilled(c, r, fill, 32);
				dl->AddCircle(c, r, border, 32, 2.2f);
				// Simple vector microphone glyph
				float mr = r * 0.24f;
				dl->AddRectFilled(ImVec2(c.x - mr, c.y - r * 0.42f), ImVec2(c.x + mr, c.y + r * 0.08f), IM_COL32(255, 255, 255, 245), mr);
				dl->AddLine(ImVec2(c.x, c.y + r * 0.16f), ImVec2(c.x, c.y + r * 0.36f), IM_COL32(255, 255, 255, 245), 2.2f);
				dl->AddLine(ImVec2(c.x - r * 0.22f, c.y + r * 0.36f), ImVec2(c.x + r * 0.22f, c.y + r * 0.36f), IM_COL32(255, 255, 255, 245), 2.2f);
			} else {
				Button::draw(renderer);
			}
		}

		//MyLog2("%f,%f",absolutePosition(), absolutePosition() + size());
		//MyLog2("countdown %d", countdown);
		//MyLog2("recording %d", recording());
		//MyLog2("press %d", press);
		
	}

	void touchPopEvent() override
	{
		countdown = 500;
		setRecording(0);
	}

	void touchPushEvent() override
	{
			//setRecording(recording() ^ 1);
		setRecording(1);
		countdown = 500;
	}

	void setRecording(bool recording) 
	{ 
		if (recording == 1) countdown = 200;
		m_recording = recording;
		this->setCaptionColor(m_recording ? ImColor(1.0f, 0.0f, 0.0f) : ImColor(1.0f, 1.0f, 1.0f));
	}

	bool recording() const { return m_recording; }

private:
	bool m_recording;
	RwTexture* m_texture_micro_on;
	RwTexture* m_texture_micro_off;
	//int countdown = 1000;
public:
	int countdown = 1000;
};