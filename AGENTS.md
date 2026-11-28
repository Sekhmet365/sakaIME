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
PNG package when preparation succeeds; otherwise it uses ordinary Weasel.
Tipsy Couple supports registered eye animation; other character animation and
manifest-driven skin definitions remain future work.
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
- Selected highlights use proportional PNG ends; hover uses reduced opacity.
- Installer includes the five originals directly. Upgrade/uninstall deletes only known
  bundled filenames and empty directories, preserving user packages and other files.
- skins/tipsy_couple/SHA256SUMS.txt records the protected artwork hashes.
  test/TestTipsySkinAssets.ps1 verifies hashes and PNG canvas contracts.

## Tipsy Couple eye animation
- couple_idle.png is the immutable stationary base. Production animation assets are
  animations/eyes/placement.csv and four approved open/halfclosed eye replacement
  tiles. Closed eyes use the base. Full-frame source variants, previews and diagnostics
  are excluded from the installer. Original artwork is never overwritten.
- EyeTiles in PngSkin.h defines exact tile dimensions and placement. Metadata must
  match this contract; WIC-decoded tiles must preserve canonical alpha and all pixels
  outside the approved eye mask support, including protected nose/glass landmarks.
  Optional animation loads atomically from the same selected static package. Missing
  or invalid tiles/metadata retain static idle; packages are never mixed.
- PngSkin retains four compact PBGRA tiles and one reusable character buffer, replacing
  pixels with memcpy rather than alpha-over. SetEyes performs no decoding, file access
  or allocation. Only displayed state changes rebuild/upload the character bitmap.
  The five GPU bitmaps are reused; cached CPU pixels recreate them after device loss.
  Cache operations serialize mutable bitmap state. Persistent CPU pixels total
  16,347,780 bytes (15.59 MiB); GPU bitmap pixels total 9,180,348 bytes (8.76 MiB)
  per D2D owner, excluding driver/decoder overhead. The CPU limit remains 32 MiB.
- TipsyEyeAnimation.h centralizes independent Closed/HalfOpen/Open eye states and
  timing: rest 4-8 s, alert 3-6 s, independent blink intervals 2.5-5 s, half-open
  transitions 66 ms, closed hold 66 ms (198-ms blink), opening/closing stagger 33-99 ms.
  Deadline transitions never replay missed ticks. Candidate updates do not restart
  the controller. Geometry, paw anchoring and 280-DIP width stay fixed.
- WeaselPanel shares the existing 33-ms timer, checks EffectiveAnimatedSkin and asset
  readiness, and invalidates Tipsy Couple only on displayed eye changes. Hide, skin
  changes and teardown stop/reset eyes without cancelling click or auto-hide timers.
  Sakaban keeps its existing draw functions, interactions and timer behavior.
- animations/SHA256SUMS.txt protects the four production tiles and metadata.
  A package-local .gitattributes prevents line-ending conversion of hashed metadata.
  TestTipsySkinAssets.ps1 -Animation -Decode validates original/derived hashes and
  decoded formats; TestTipsyEyeTiles.ps1 checks all nine eye combinations, stationary
  pixels, alpha and memory budget. TestTipsyEyeAnimation.cpp exercises seeded timing
  traces and lifecycle through TestTipsyEyeAnimation.ps1 in Windows CI.
