# SakaIME

SakaIME is a customized Windows Rime Weasel fork.

## Architecture
- include/WeaselIPCData.h defines UIStyle, comparison and Boost IPC serialization.
- RimeWithWeasel/RimeWithWeasel.cpp loads global style and schema overrides.
- WeaselUI/Layout.cpp applies DPI-scaled margins; concrete layouts size candidates dynamically.
- WeaselUI/WeaselPanel.cpp owns Direct2D rendering, interactions and the 33 ms animation timer.
- UIStyle::EffectiveAnimatedSkin is the shared policy for layout, rendering and animation.

## Current goal
Support style/animated_skin: sakaban, tipsy_couple and default.
Missing global values select Sakaban; missing or invalid schema values preserve inheritance.
Sakaban retains its existing drawings and interactions. tipsy_couple currently uses ordinary
Weasel rendering and margins; PNG loading and artwork are future work.
Animated skins currently apply only to non-fullscreen horizontal candidate layouts.

## Development constraints
- Work incrementally and preserve Sakaban coordinates, appearance, expressions, tracking,
  hover interactions, particles and timing.
- Reuse Direct2D and the existing 33 ms timer; preserve DPI scaling and dynamic layout.
- Skin switches must not cancel click or auto-hide timers.
- Append IPC fields without reordering existing fields. Communicating components must
  be rebuilt and deployed together after this IPC contract change.
- Format modified C++ files with clang-format 18 and check with --dry-run --Werror.
- Run git diff --check and review the complete diff.
- Windows compilation is verified separately through GitHub Actions.
- Do not commit, push, switch branches or modify global Git configuration without approval.
- Leave .vscode/settings.json untouched.

## Interactive skin preference
- The tray Switch Skin menu selects Sakaban, Tipsy Couple, Classic Weasel,
  or Use Configuration Default.
- HKCU\Software\Rime\SakaIME, AnimatedSkin (REG_SZ), stores sakaban,
  tipsy_couple or default. Removing the value restores YAML resolution.
- Precedence: valid user preference, schema YAML, global YAML, Sakaban.
  User YAML files are never written by this feature.
- RimeWithWeaselHandler resolves each session independently. Existing sessions
  become unsynchronized after selection; future sessions use the same policy.
- A skin-only IPC query returns the current resolved skin without changing UIStyle
  serialization. TSF clients requery before applying UI updates and upon asynchronous
  notification, preventing delayed style responses from changing the rendered skin.
- Each TSF candidate list owns a hidden notification window on its creating thread.
  The server posts registered messages after releasing the API mutex. Notifications
  contain no state; clients query current state, including after override removal.
- Registry failures leave the old selection active. Error dialogs and notifications
  run outside the API mutex. Skin refresh never explicitly shows hidden panels.

- Skin queries use a pointer-free SendMessageTimeout (100 ms, SMTO_BLOCK) and a
  tagged reply. The server uses try-lock; unavailable, busy or incompatible servers
  return no selection. Clients retain the last confirmed skin and retry after
  500 ms on their notification window, without touching candidate-window timers.
- Tray selection also uses try-lock and a 50 ms retry timer, avoiding a window-thread
  wait on pipe workers. Only the latest pending selection is retained.
- Notification class registration and removal are serialized within the TSF module.
- The added query command requires matching client/server binaries; UIStyle archive
  fields are unchanged. Mixed versions fail the query safely but lack live switching.

## Skin menu entry points
- include/SkinMenu.h builds the shared checked submenu with scoped HMENU ownership.
- Server WeaselTrayIcon::CustomizeMenu and TSF CLangBarItemButton::OnClick and
  InitMenu all invoke the same builder without changing localized resources.
- HMENU2ITfMenu recursively copies submenu trees, command IDs, separators, checked,
  radio-checked and disabled states, and releases returned ITfMenu interfaces.
- TSF skin commands post WM_COMMAND directly to the server window, avoiding
  synchronous pipe forwarding and preserving the existing deferred server handler.
- Menu construction failures are logged; unrelated menu entries remain available.
