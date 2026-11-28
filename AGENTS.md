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
Sakaban retains its existing drawings and interactions. tipsy_couple uses the supplied
static PNG package when preparation succeeds; otherwise it uses ordinary Weasel.
Character animation and manifest-driven skin definitions remain future work.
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

## Static PNG skin contract
- WeaselUI/PngSkin.h owns the typed TipsySkinDescriptor. All source dimensions,
  filenames, 280-DIP character width, source paw anchor y=640, 1-DIP overlap,
  source panel edge y=51, padding, highlight cap and cache/layout limits live there.
  Compact defaults use panel scale floor 0.14, symmetric source inset 70 and
  4-DIP content padding. Layout enforces the canvas height floor and grows for
  text, preedit and wrapped rows; configured larger margins/minima still apply.
- Panel slices use full 352-pixel canvases and one uniform vertical/cap scale.
  Only the center stretches horizontally. Shared rounded destination seams prevent
  raster gaps. Character width is independent of panel width and uses uniform scaling.
- PngSkinLayout reuses HorizontalLayout measurement/wrapping, conservatively reserves
  cap/padding space, then translates all candidate, text, paging, status and preedit
  span rectangles by the same character reservation. Pathological layouts fall back.
  Decorative minimum width can exceed a configured max_width; text is never squeezed.
- PngSkin discovers a complete five-file package in RimeUserDir/skins/tipsy_couple
  before installation-root/skins/tipsy_couple. Installation-root lookup checks both
  registry views and falls back to our module directory, never the TSF host executable.
  A complete but corrupt user package falls back to ordinary rendering, not mixed assets.
- WIC decoding converts to 32bpp premultiplied BGRA and commits CPU pixels atomically.
  All five source canvas sizes must match the descriptor. CPU storage is capped at
  32 MiB per D2D owner (the supplied package uses about 8.8 MiB).
- Preparation runs only in Refresh. CPU pixels survive context recreation. GPU bitmaps
  are per D2D context, uploaded atomically and cleared on context recreation/release.
  DeviceResources generations invalidate other contexts after a shared device reset.
- Successful packages remain cached for the owner's lifetime. Failed preparation is
  negatively cached until skin reselection or owner recreation. No per-paint file access.
- Tipsy Couple remains static and never starts the 33 ms animation timer.
  Selected highlights use proportional PNG ends; hover uses reduced opacity.
- Installer includes the five originals directly. Upgrade/uninstall deletes only known
  bundled filenames and empty directories, preserving user packages and other files.
- skins/tipsy_couple/SHA256SUMS.txt records the protected artwork hashes.
  test/TestTipsySkinAssets.ps1 verifies hashes and PNG canvas contracts.
