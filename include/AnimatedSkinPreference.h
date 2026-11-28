#pragma once
#include <Windows.h>
#include <WeaselIPCData.h>
#include <optional>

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
  if (wcscmp(value, L"sakaban") == 0)
    return UIStyle::AnimatedSkin::Sakaban;
  if (wcscmp(value, L"tipsy_couple") == 0)
    return UIStyle::AnimatedSkin::TipsyCouple;
  if (wcscmp(value, L"default") == 0)
    return UIStyle::AnimatedSkin::Default;
  return {};
}
inline LSTATUS WriteSkinPreference(int selection) {
  if (selection < -1 || selection > 2)
    return ERROR_INVALID_PARAMETER;
  if (selection == -1) {
    const auto result = RegDeleteKeyValueW(HKEY_CURRENT_USER,
                                           kSkinPreferenceKey, L"AnimatedSkin");
    return result == ERROR_FILE_NOT_FOUND || result == ERROR_PATH_NOT_FOUND
               ? ERROR_SUCCESS
               : result;
  }
  if (selection > 2)
    return ERROR_INVALID_PARAMETER;
  const wchar_t* value = selection == 0   ? L"sakaban"
                         : selection == 1 ? L"tipsy_couple"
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
