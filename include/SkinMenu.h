#pragma once
#include <AnimatedSkinPreference.h>
#include <resource.h>

namespace weasel {
class OwnedMenu {
 public:
  explicit OwnedMenu(HMENU menu) : menu_(menu) {}
  ~OwnedMenu() {
    if (menu_)
      ::DestroyMenu(menu_);
  }
  OwnedMenu(const OwnedMenu&) = delete;
  OwnedMenu& operator=(const OwnedMenu&) = delete;
  HMENU get() const { return menu_; }
  void release() { menu_ = nullptr; }

 private:
  HMENU menu_;
};

inline bool AddSkinSubmenu(HMENU parent) {
  OwnedMenu skins(::CreatePopupMenu());
  if (!skins.get())
    return false;
  if (
#ifndef SAKAIME_SLEEPY_CAT_EDITION
      !::AppendMenuW(skins.get(), MF_STRING, ID_WEASELTRAY_SKIN_SAKABAN,
                     L"Sakaban") ||
      !::AppendMenuW(skins.get(), MF_STRING, ID_WEASELTRAY_SKIN_TIPSY,
                     L"Tipsy Couple") ||
#endif
      !::AppendMenuW(skins.get(), MF_STRING, ID_WEASELTRAY_SKIN_SLEEPY_CAT,
                     L"Sleepy Cat") ||
      !::AppendMenuW(skins.get(), MF_STRING, ID_WEASELTRAY_SKIN_CLASSIC,
                     L"Classic Weasel") ||
      !::AppendMenuW(skins.get(), MF_SEPARATOR, 0, nullptr) ||
      !::AppendMenuW(skins.get(), MF_STRING, ID_WEASELTRAY_SKIN_CONFIG,
                     L"Use Configuration Default"))
    return false;
  const auto preference = ReadSkinPreference();
  const UINT selected = !preference ? ID_WEASELTRAY_SKIN_CONFIG
                        : *preference == UIStyle::AnimatedSkin::Sakaban
                            ? ID_WEASELTRAY_SKIN_SAKABAN
                        : *preference == UIStyle::AnimatedSkin::TipsyCouple
                            ? ID_WEASELTRAY_SKIN_TIPSY
                        : *preference == UIStyle::AnimatedSkin::SleepyCat
                            ? ID_WEASELTRAY_SKIN_SLEEPY_CAT
                            : ID_WEASELTRAY_SKIN_CLASSIC;
  if (::CheckMenuItem(skins.get(), selected, MF_BYCOMMAND | MF_CHECKED) ==
      static_cast<DWORD>(-1))
    return false;
  MENUITEMINFOW item = {};
  item.cbSize = sizeof(item);
  item.fMask = MIIM_SUBMENU | MIIM_STRING | MIIM_ID;
  item.wID = 0;
  item.hSubMenu = skins.get();
  item.dwTypeData = const_cast<wchar_t*>(L"Switch Skin");
  if (!::InsertMenuItemW(parent, 0, TRUE, &item))
    return false;
  // The parent owns the complete submenu tree after successful insertion.
  skins.release();
  return true;
}
}  // namespace weasel
