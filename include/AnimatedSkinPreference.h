#pragma once
#include <Windows.h>
#include <WeaselIPCData.h>
#include <optional>
#include <resource.h>

namespace weasel {
inline constexpr wchar_t kSkinPreferenceKey[] = L"Software\\Rime\\SakaIME";
inline constexpr wchar_t kSkinWindowClass[] = L"SakaIME.SkinPreference";
inline UINT SkinPreferenceMessage() {
  return RegisterWindowMessageW(L"SakaIME.SkinPreferenceChanged.v1");
}
inline std::optional<UIStyle::AnimatedSkin> ReadSkinPreference() {
  wchar_t value[32] = {};
  DWORD size = sizeof(value);
  if (RegGetValueW(HKEY_CURRENT_USER, kSkinPreferenceKey, L"AnimatedSkin",
                   RRF_RT_REG_SZ, nullptr, value, &size) != ERROR_SUCCESS)
    return {};
#ifndef SAKAIME_SLEEPY_CAT_EDITION
  if (wcscmp(value, L"sakaban") == 0)
    return UIStyle::AnimatedSkin::Sakaban;
  if (wcscmp(value, L"tipsy_couple") == 0)
    return UIStyle::AnimatedSkin::TipsyCouple;
#endif
  if (wcscmp(value, L"sleepy_cat") == 0)
    return UIStyle::AnimatedSkin::SleepyCat;
  if (wcscmp(value, L"default") == 0)
    return UIStyle::AnimatedSkin::Default;
  return {};
}
// Selection numbers are independent of enum values and menu command IDs.
inline std::optional<int> SkinSelectionForCommand(UINT command) {
  switch (command) {
#ifndef SAKAIME_SLEEPY_CAT_EDITION
    case ID_WEASELTRAY_SKIN_SAKABAN:
      return 0;
    case ID_WEASELTRAY_SKIN_TIPSY:
      return 1;
#endif
    case ID_WEASELTRAY_SKIN_CLASSIC:
      return 2;
    case ID_WEASELTRAY_SKIN_SLEEPY_CAT:
      return 3;
    case ID_WEASELTRAY_SKIN_CONFIG:
      return -1;
    default:
      return {};
  }
}
inline LSTATUS WriteSkinPreference(int selection) {
#ifdef SAKAIME_SLEEPY_CAT_EDITION
  if (selection == 0 || selection == 1)
    return ERROR_INVALID_PARAMETER;
#endif
  if (selection < -1 || selection > 3)
    return ERROR_INVALID_PARAMETER;
  if (selection == -1) {
    const auto result = RegDeleteKeyValueW(HKEY_CURRENT_USER,
                                           kSkinPreferenceKey, L"AnimatedSkin");
    return result == ERROR_FILE_NOT_FOUND || result == ERROR_PATH_NOT_FOUND
               ? ERROR_SUCCESS
               : result;
  }
  const wchar_t* value = selection == 0   ? L"sakaban"
                         : selection == 1 ? L"tipsy_couple"
                         : selection == 3 ? L"sleepy_cat"
                                          : L"default";
  HKEY key = nullptr;
  LSTATUS result =
      RegCreateKeyExW(HKEY_CURRENT_USER, kSkinPreferenceKey, 0, nullptr, 0,
                      KEY_SET_VALUE, nullptr, &key, nullptr);
  if (result != ERROR_SUCCESS)
    return result;
  result = RegSetValueExW(
      key, L"AnimatedSkin", 0, REG_SZ, reinterpret_cast<const BYTE*>(value),
      static_cast<DWORD>((wcslen(value) + 1) * sizeof(wchar_t)));
  RegCloseKey(key);
  return result;
}
inline void NotifySkinPreference() {
  EnumWindows(
      [](HWND window, LPARAM) -> BOOL {
        wchar_t name[64] = {};
        if (GetClassNameW(window, name, 64) &&
            wcscmp(name, kSkinWindowClass) == 0)
          PostMessageW(window, SkinPreferenceMessage(), 0, 0);
        return TRUE;
      },
      0);
}
}  // namespace weasel
