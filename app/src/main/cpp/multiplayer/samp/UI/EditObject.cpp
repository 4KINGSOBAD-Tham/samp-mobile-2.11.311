//
// Created by admin on 17.08.2023.
//

#include "EditObject.h"
#include <algorithm>
#include <jni.h>
#include "samp/main.h"

#include "samp/Multiplayer/Multiplayer.h"
#include "samp/Network/Network.h"
#include "samp/GUI/gui.h"
#include "samp/Utils/JNIUtil.h"

extern CJavaWrapper *pJavaWrapper;
extern UI *pUI;
extern CNetGame *pNetGame;

static CVector s_origOffset, s_origRot, s_origScale;

void CObjectEditor::startEditPlayerAttach(int slot)
{
    auto ped = pNetGame ? pNetGame->GetPlayerPool()->GetLocalPlayer()->GetPlayerPed() : nullptr;
    auto attach = ped ? ped->GetAttachedObject(slot) : nullptr;
    if (!attach) {
        if (pUI && pUI->chat()) pUI->chat()->addDebugMessage("Invalid attach slot %d", slot);
        return;
    }
    s_origOffset = attach->vecOffset;
    s_origRot = attach->vecRotation;
    s_origScale = attach->vecScale;

    FLog("[CUSTOM] startEditPlayerAttach: slot=%d model=%u bone=%u off=(%.3f,%.3f,%.3f)",
         slot, attach->dwModelId, attach->dwSampBone,
         attach->vecOffset.x, attach->vecOffset.y, attach->vecOffset.z);

    CObjectEditor::iEditedId = slot;
    CObjectEditor::editType = TYPE_PLAYER_ATTACH;
    CObjectEditor::time = GetTickCount();

    CObjectEditor::showGui();
}

void CObjectEditor::startEditObject(uint16_t objectId)
{

}

void CObjectEditor::showGui() {
    pJavaWrapper->ShowEditObject();

    bIsToggle = true;
}


extern "C"
JNIEXPORT void JNICALL
Java_com_kurdish_roleplay_game_ui_AttachEdit_Exit(JNIEnv *env, jobject thiz) {
    if (CObjectEditor::editType == CObjectEditor::TYPE_PLAYER_ATTACH && pNetGame) {
        auto ped = pNetGame->GetPlayerPool()->GetLocalPlayer()->GetPlayerPed();
        auto attach = ped ? ped->GetAttachedObject(CObjectEditor::iEditedId) : nullptr;
        if (attach) {
            attach->vecOffset = s_origOffset;
            attach->vecRotation = s_origRot;
            attach->vecScale = s_origScale;
            CObjectEditor::SendOnEditAttach(
                CObjectEditor::EDIT_RESPONSE_CANCEL,
                CObjectEditor::iEditedId,
                attach->iRawModelId ? attach->iRawModelId : (int32_t)attach->dwModelId,
                attach->dwSampBone,
                attach->vecOffset,
                attach->vecRotation,
                attach->vecScale
            );
        }
    }
    CObjectEditor::bIsToggle = false;
    CObjectEditor::editType = CObjectEditor::TYPE_NONE;
    CObjectEditor::iEditedId = INVALID_EDITED_SLOT;
}

void CObjectEditor::SendOnEditAttach(int response, int index, int modelid, int bone, CVector offset, CVector rot, CVector scale){
    if (!pNetGame || !pNetGame->GetRakClient()) {
        FLog("[CUSTOM] SendOnEditAttach: aborted (no RakClient)");
        return;
    }

    RakNet::BitStream bsSend;

    bsSend.Write((uint32_t)response);
    bsSend.Write((uint32_t)index);
    bsSend.Write((int32_t)modelid);
    bsSend.Write((uint32_t)bone);
    bsSend.Write(offset);
    bsSend.Write(rot);
    bsSend.Write(scale);

    FLog("[CUSTOM] SendOnEditAttach: resp=%d slot=%d model=%d bone=%d off=(%.3f,%.3f,%.3f) rot=(%.1f,%.1f,%.1f) scale=(%.2f,%.2f,%.2f) bits=%d",
         response, index, modelid, bone,
         offset.x, offset.y, offset.z,
         rot.x, rot.y, rot.z,
         scale.x, scale.y, scale.z,
         bsSend.GetNumberOfBitsUsed());

    pNetGame->GetRakClient()->RPC(&RPC_EditAttachedObject, &bsSend, HIGH_PRIORITY, RELIABLE_ORDERED, 0, false, UNASSIGNED_NETWORK_ID, nullptr);
}
extern "C"
JNIEXPORT void JNICALL
Java_com_kurdish_roleplay_game_ui_AttachEdit_AttachClick(JNIEnv *env, jobject thiz, jint button_type,
                                                  jboolean button_id) {
    if (CObjectEditor::editType != CObjectEditor::TYPE_PLAYER_ATTACH || !pNetGame) return;
    auto ped = pNetGame->GetPlayerPool()->GetLocalPlayer()->GetPlayerPed();
    auto attach = ped ? ped->GetAttachedObject(CObjectEditor::iEditedId) : nullptr;
    if (!attach) return;

    const float dir = button_id ? 1.0f : -1.0f;
    switch (button_type) {
        case 0: attach->vecOffset.y += dir * 0.01f; break;   // POSITION_Y
        case 1: attach->vecOffset.z += dir * 0.01f; break;   // POSITION_Z
        case 2: attach->vecOffset.x += dir * 0.01f; break;   // POSITION_X
        case 3: {                                           // SCALE
            float step = dir * 0.02f;
            attach->vecScale.x = std::clamp(attach->vecScale.x + step, 0.05f, 5.0f);
            attach->vecScale.y = std::clamp(attach->vecScale.y + step, 0.05f, 5.0f);
            attach->vecScale.z = std::clamp(attach->vecScale.z + step, 0.05f, 5.0f);
            break;
        }
        case 4: attach->vecRotation.x += dir * 2.0f; break; // ROT_X
        case 5: attach->vecRotation.y += dir * 2.0f; break; // ROT_Y
        case 6: attach->vecRotation.z += dir * 2.0f; break; // ROT_Z
        default: break;
    }

    FLog("AttachClick: type=%d dir=%.0f off=(%.2f,%.2f,%.2f) rot=(%.1f,%.1f,%.1f) scale=(%.2f,%.2f,%.2f)",
         (int)button_type, dir,
         attach->vecOffset.x, attach->vecOffset.y, attach->vecOffset.z,
         attach->vecRotation.x, attach->vecRotation.y, attach->vecRotation.z,
         attach->vecScale.x, attach->vecScale.y, attach->vecScale.z);
}
extern "C"
JNIEXPORT void JNICALL
Java_com_kurdish_roleplay_game_ui_AttachEdit_Save(JNIEnv *env, jobject thiz) {
    FLog("[CUSTOM] AttachEdit_Save: editType=%d slot=%d pNetGame=%p", (int)CObjectEditor::editType, CObjectEditor::iEditedId, pNetGame);
    if (CObjectEditor::editType == CObjectEditor::TYPE_PLAYER_ATTACH && pNetGame) {
        auto ped = pNetGame->GetPlayerPool()->GetLocalPlayer()->GetPlayerPed();
        auto attach = ped ? ped->GetAttachedObject(CObjectEditor::iEditedId) : nullptr;
        FLog("[CUSTOM] AttachEdit_Save: ped=%p attach=%p", ped, attach);
        if (attach) {
            CObjectEditor::SendOnEditAttach(
                CObjectEditor::EDIT_RESPONSE_FINAL,
                CObjectEditor::iEditedId,
                attach->iRawModelId ? attach->iRawModelId : (int32_t)attach->dwModelId,
                attach->dwSampBone,
                attach->vecOffset,
                attach->vecRotation,
                attach->vecScale
            );
        }
    }
    CObjectEditor::bIsToggle = false;
    CObjectEditor::editType = CObjectEditor::TYPE_NONE;
    CObjectEditor::iEditedId = INVALID_EDITED_SLOT;
}