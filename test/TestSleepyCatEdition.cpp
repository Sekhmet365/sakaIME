#include <Windows.h>
#include <cassert>
#include <SkinMenu.h>

int main() {
  using namespace weasel;
#ifdef SAKAIME_SLEEPY_CAT_EDITION
  constexpr bool sleepy = true;
#else
  constexpr bool sleepy = false;
#endif
  assert(UIStyle().animated_skin == (sleepy ? UIStyle::AnimatedSkin::SleepyCat
                                            : UIStyle::AnimatedSkin::Sakaban));
  for (int selection : {-1, 0, 1, 2, 3}) {
    assert(WriteSkinPreference(-1) == ERROR_SUCCESS);
    const bool excluded = sleepy && (selection == 0 || selection == 1);
    assert(WriteSkinPreference(selection) ==
           (excluded ? ERROR_INVALID_PARAMETER : ERROR_SUCCESS));
    assert(SkinSelectionForCommand(ID_WEASELTRAY_SKIN_SAKABAN).has_value() ==
           !sleepy);
    assert(SkinSelectionForCommand(ID_WEASELTRAY_SKIN_TIPSY).has_value() ==
           !sleepy);
    OwnedMenu parent(CreatePopupMenu());
    assert(AddSkinSubmenu(parent.get()));
    HMENU menu = GetSubMenu(parent.get(), 0);
    assert(GetMenuItemCount(menu) == (sleepy ? 4 : 6));
    assert((GetMenuState(menu, ID_WEASELTRAY_SKIN_SAKABAN, MF_BYCOMMAND) !=
            static_cast<UINT>(-1)) == !sleepy);
    assert((GetMenuState(menu, ID_WEASELTRAY_SKIN_TIPSY, MF_BYCOMMAND) !=
            static_cast<UINT>(-1)) == !sleepy);
    const UINT command = selection == -1 || excluded ? ID_WEASELTRAY_SKIN_CONFIG
                         : selection == 0 ? ID_WEASELTRAY_SKIN_SAKABAN
                         : selection == 1 ? ID_WEASELTRAY_SKIN_TIPSY
                         : selection == 2 ? ID_WEASELTRAY_SKIN_CLASSIC
                                          : ID_WEASELTRAY_SKIN_SLEEPY_CAT;
    assert(GetMenuState(menu, command, MF_BYCOMMAND) & MF_CHECKED);
  }
  // Emulate preferences left by the Full Edition without rewriting them.
  for (const wchar_t* value : {L"sakaban", L"tipsy_couple", L"invalid"}) {
    HKEY key = nullptr;
    assert(RegOpenKeyExW(HKEY_CURRENT_USER, kSkinPreferenceKey, 0,
                         KEY_SET_VALUE, &key) == ERROR_SUCCESS);
    assert(RegSetValueExW(
               key, L"AnimatedSkin", 0, REG_SZ,
               reinterpret_cast<const BYTE*>(value),
               static_cast<DWORD>((wcslen(value) + 1) * sizeof(wchar_t))) ==
           ERROR_SUCCESS);
    RegCloseKey(key);
    assert(ReadSkinPreference().has_value() ==
           (!sleepy && wcscmp(value, L"invalid") != 0));
    OwnedMenu parent(CreatePopupMenu());
    assert(AddSkinSubmenu(parent.get()));
  }
  assert(WriteSkinPreference(-1) == ERROR_SUCCESS);
}
