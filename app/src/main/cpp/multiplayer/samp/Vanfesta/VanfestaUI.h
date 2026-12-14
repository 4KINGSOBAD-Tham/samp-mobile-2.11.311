#pragma once

#include <cstdint>
#include "vendor/imgui/imgui.h"

namespace VanfestaUI
{
    void Initialize();
    void Shutdown();
    void Render();

    // Handles Vanfesta custom RakNet packets (220..226). Returns true if consumed.
    bool OnPacketReceived(uint8_t packetId, const uint8_t* data, uint32_t length);

    void OnConnected();
    void OnDisconnected();

    // Touch / input routing
    bool ShouldBlockGameTouch();
    bool HandleTouch(const ImVec2& pos, int touchType); // 1=pop, 2=push, 3=move

    // Mobile HUD button triggers
    void ToggleInventory();
    bool IsPromptActive();
    bool TryTriggerPromptByKey(char keyChar);
}
