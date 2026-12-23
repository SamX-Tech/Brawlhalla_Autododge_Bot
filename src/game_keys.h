#pragma once

#include <windows.h>

// Keys the bot sends to the game. They must match the in-game keyboard bindings:
// Move Left A, Move Right D, Aim Up W, Drop S, Jump Space, Quick Attack J, Heavy Attack L, Throw Item K.
// The dodge key comes from config (hotkeys.dodge, default SHIFT).
namespace GameKeys {
constexpr WORD Left = 'A';
constexpr WORD Right = 'D';
constexpr WORD Up = 'W';
constexpr WORD Down = 'S';
constexpr WORD Jump = VK_SPACE;
constexpr WORD LightAttack = 'J';
constexpr WORD HeavyAttack = 'L';
constexpr WORD ThrowItem = 'K';

// True when the player is physically holding this key, so the bot must not tap it and release it under them.
inline bool PlayerHolds(WORD vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }
}  // namespace GameKeys
