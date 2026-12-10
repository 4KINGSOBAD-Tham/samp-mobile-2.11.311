#include "samp/main.h"
#include "samp/GUI/gui.h"
#include "samp/Multiplayer/Multiplayer.h"
#include "samp/Network/Network.h"
#include "samp/Network/LocalPlayer.h"
#include "samp/Network/Network.h"
#include "PlayerTabList.h"
#include "samp/UI/ScoreBoard.h"
#include "samp/Network/LocalPlayer.h"

extern UI* pUI;
extern CNetGame* pNetGame;
extern CGame *pGame;
extern CScoreBoard* pScoreBoard;

bool bNeedEnterVehicle = false;
bool OpenButton = false;
int Tab = 0;

ButtonPanel::ButtonPanel()
	: Layout(Orientation::HORIZONTAL)
{

    m_bTab = new Button("TAB", UISettings::fontSize() / 2);
	m_bOpen = new OButton(">>", UISettings::fontSize() / 2);
	m_bQuickN = new Button("N", UISettings::fontSize() / 2);
	m_bBag = new Button("กระเป๋า", UISettings::fontSize() / 2);
	m_bSettings = new Button("ตั้งค่า", UISettings::fontSize() / 2);
	CButton* m_bClose = new CButton("<<", UISettings::fontSize() / 2);
	CButton* m_bEsc = new CButton("ESC", UISettings::fontSize() / 2);
	CButton* m_bAlt = new CButton("ALT", UISettings::fontSize() / 2);
    CButton* m_bSV = new CButton("SV", UISettings::fontSize() / 2);
	m_bH = new CButton("H", UISettings::fontSize() / 2);
	CButton* m_bY = new CButton("Y", UISettings::fontSize() / 2);
	CButton* m_bN = new CButton("N", UISettings::fontSize() / 2);
	CButton* m_bF = new CButton("F", UISettings::fontSize() / 2);
	CButton* m_bP = new CButton("+", UISettings::fontSize() / 2);
	CButton* m_bG = new CButton("G", UISettings::fontSize() / 2);
	CButton* m_bFOOD = new CButton("FOOD", UISettings::fontSize() / 2);
	CButton* m_bGPS = new CButton("GPS", UISettings::fontSize() / 2);
	CButton* m_bD = new CButton("D", UISettings::fontSize() / 2);
	CButton* m_bUSE = new CButton("USE", UISettings::fontSize() / 2);
	CButton* m_b2 = new CButton("2", UISettings::fontSize() / 2);


    m_bSV->setCallback([]()
    {
        if (!pNetGame) return;

        CPlayerPool* pool = pNetGame->GetPlayerPool();
        if (!pool) return;

        CLocalPlayer* lp = pool->GetLocalPlayer();
        if (!lp) return;

        lp->ProcessDriveByExitHead();
    });
    m_bTab->setCallback([]()
    {
        pScoreBoard->Toggle();
    });
    m_bQuickN->setCallback([]()
    {
        LocalPlayerKeys.bKeys[ePadKeys::KEY_NO] = true;
    });
    m_bBag->setCallback([]()
    {
        if (pNetGame) pNetGame->SendChatCommand("/cefkey I");
    });
    m_bSettings->setCallback([]()
    {
        extern void OpenMobilePauseMenu();
        OpenMobilePauseMenu();
    });
    m_bOpen->setCallback([]() { OpenButton = true; });
    m_bClose->setCallback([]() { OpenButton = false; });
    m_bEsc->setCallback([m_bEsc]() {
        if (pNetGame && m_bEsc->visible()) {
            //CTextDrawPool *pTextDrawPool = pNetGame->GetTextDrawPool();
           // if (pTextDrawPool) {
            //    pTextDrawPool->SetSelectState(false, 0);
			//}
		}});
	m_bAlt->setCallback([m_bAlt]() {
		if(m_bAlt->visible())
			LocalPlayerKeys.bKeys[ePadKeys::KEY_WALK] = true;
	});
	m_bH->setCallback([this]() {
		if(m_bH->visible())
			LocalPlayerKeys.bKeys[ePadKeys::KEY_CTRL_BACK] = true; });
	m_bY->setCallback([m_bY]() { if(m_bY->visible()) LocalPlayerKeys.bKeys[ePadKeys::KEY_YES] = true; });
	m_bN->setCallback([m_bN]() { if(m_bN->visible()) LocalPlayerKeys.bKeys[ePadKeys::KEY_NO] = true; });
	m_bF->setCallback([m_bF]() { if(m_bF->visible()) LocalPlayerKeys.bKeys[ePadKeys::KEY_SECONDARY_ATTACK] = true; });
	m_bP->setCallback([m_bP]() { if(m_bP->visible()) LocalPlayerKeys.bKeys[ePadKeys::KEY_SUBMISSION] = true; });
	m_bG->setCallback([m_bG]() { if(m_bG->visible()) bNeedEnterVehicle = true; });
	//m_bFOOD->setCallback([]() { pGame->FindPlayerPed()->SetCuffedOrCarry(1, 0); pGame->FindPlayerPed()->ProcessCuffAndCarry(); });
	m_bGPS->setCallback([]() { pNetGame->SendChatCommand("/gps"); });
	m_bD->setCallback([]() { LocalPlayerKeys.bKeys[ePadKeys::KEY_SUBMISSION] = true; });
	m_bUSE->setCallback([]() { LocalPlayerKeys.bKeys[ePadKeys::KEY_ANALOG_LEFT] = true; });
	m_b2->setCallback([m_b2]() { if(m_b2->visible()) LocalPlayerKeys.bKeys[ePadKeys::KEY_SUBMISSION] = true; });
	this->addChild(m_bClose);
    //this->addChild(m_bBind);
	this->addChild(m_bTab);
	this->addChild(m_bEsc);
	this->addChild(m_bAlt);
    this->addChild(m_bSV);
	this->addChild(m_bH);
	this->addChild(m_bF);//UI->add(btn);
	//if (Server == 10) this->addChild(m_bP);
	this->addChild(m_bY);
	this->addChild(m_bN);
	//if (Server == 24) this->addChild(m_bD);
	//if (Server == 24) this->addChild(m_bUSE);
	this->addChild(m_bG);
	//this->addChild(m_bFOOD);
	//if (Server == 21) this->addChild(m_bGPS);
	this->addChild(m_b2);
	this->addChild(m_bOpen);
	this->addChild(m_bQuickN);
	this->addChild(m_bBag);
	this->addChild(m_bSettings);


	//m_bOpen->setPosition(ImVec2(5.0f, 140.0f));
	//m_bF->setColor(ImColor(0.11f, 0.11f, 0.11f, 0.80f));
}

void ButtonPanel::performLayout()
{
    Layout::performLayout();

    if (m_bOpen && m_bTab)
    {
        m_bOpen->setPosition(ImVec2(15.0f, 15.0f));

        ImVec2 openPos = m_bOpen->position();
        ImVec2 openSize = m_bOpen->size();
        m_bTab->setPosition(ImVec2(openPos.x + openSize.x + 10.0f, openPos.y));

        float nextX = m_bTab->position().x + m_bTab->size().x + 10.0f;
        float rowY = openPos.y;
        if (m_bQuickN) {
            m_bQuickN->setPosition(ImVec2(nextX, rowY));
            nextX += m_bQuickN->size().x + 10.0f;
        }
        if (m_bBag) {
            m_bBag->setPosition(ImVec2(nextX, rowY));
            nextX += m_bBag->size().x + 10.0f;
        }
        if (m_bSettings) {
            m_bSettings->setPosition(ImVec2(nextX, rowY));
        }
    }
}
