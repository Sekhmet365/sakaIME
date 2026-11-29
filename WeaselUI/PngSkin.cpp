#include "PngSkin.h"
#include <WeaselUtility.h>
#include <wincodec.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <string>
#include <fstream>
#include <sstream>
#include <cstring>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

using namespace weasel;
using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;

const PngSkinDescriptor& weasel::TipsyDescriptor() {
  static const PngSkinDescriptor descriptor{
      L"tipsy_couple",
      true,
      {{{L"characters/couple_idle.png", 2172, 724},
        {L"panel/panel_left.png", 340, 352},
        {L"panel/panel_center.png", 1260, 352},
        {L"panel/panel_right.png", 292, 352},
        {L"panel/candidate_highlight.png", 365, 155}}},
      280,
      640,
      1,
      51,
      0.14f,
      70,
      4,
      8,
      64,
      78,
      1,
      24,
      16384};
  return descriptor;
}

const PngSkinDescriptor& weasel::SleepyDescriptor() {
  static const PngSkinDescriptor descriptor{
      L"sleepy_cat",
      false,
      {{{L"characters/cat_idle.png", 720, 240},
        {L"panel/panel_left.png", 171, 164},
        {L"panel/panel_center.png", 897, 164},
        {L"panel/panel_right.png", 160, 164},
        {L"panel/candidate_highlight.png", 303, 124}}},
      250,  // Character canvas width in DIPs; never stretched with the panel.
      211,  // Lower resting silhouette in the immutable idle canvas.
      5,    // Resting overlap with the panel's top gold border.
      5,    // Source top border of the center slice.
      0.25f,
      32,
      3,
      6,
      64,
      32,
      1,
      24,
      16384,
      4,  // Left source ends at x=167, before its transparent right gutter.
      5,  // Exclude stray top-row artwork outside the actual left cap.
      1.035f};  // Fixed envelope for 3.5% breathing; no frame geometry changes.
  return descriptor;
}

namespace {
fs::path UserRoot() {
  std::wstring path;
  if (RegGetStringValue(HKEY_CURRENT_USER, L"Software\\Rime\\Weasel",
                        L"RimeUserDir", path) == ERROR_SUCCESS &&
      !path.empty())
    return path;
  wchar_t expanded[32768] = {};
  DWORD length = ExpandEnvironmentStringsW(L"%APPDATA%\\Rime", expanded, 32768);
  return length && length <= 32768 ? fs::path(expanded) : fs::path();
}

fs::path BundledRoot() {
  for (REGSAM view : {KEY_WOW64_32KEY, KEY_WOW64_64KEY}) {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"Software\\Rime\\Weasel", 0,
                      KEY_QUERY_VALUE | view, &key) != ERROR_SUCCESS)
      continue;
    wchar_t value[32768] = {};
    DWORD size = sizeof(value);
    LSTATUS result = RegGetValueW(key, nullptr, L"WeaselRoot", RRF_RT_REG_SZ,
                                  nullptr, value, &size);
    RegCloseKey(key);
    if (result == ERROR_SUCCESS && value[0])
      return value;
  }
  // Resolve our module, never the executable of a TSF host application.
  HMODULE module = nullptr;
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                              GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                          reinterpret_cast<LPCWSTR>(&TipsyDescriptor), &module))
    return {};
  wchar_t file[32768] = {};
  DWORD length = GetModuleFileNameW(module, file, 32768);
  return length && length < 32768 ? fs::path(file).parent_path() : fs::path();
}

fs::path PackageRoot(const PngSkinDescriptor& descriptor) {
  for (const auto& base : {UserRoot(), BundledRoot()}) {
    if (base.empty())
      continue;
    fs::path package = base / L"skins" / descriptor.packageDirectory;
    bool complete = true;
    for (const auto& asset : descriptor.assets) {
      std::error_code error;
      if (!fs::is_regular_file(package / asset.path, error) || error) {
        complete = false;
        break;
      }
    }
    if (complete)
      return package;
  }
  return {};
}

bool Decode(IWICImagingFactory* factory,
            const fs::path& file,
            const PngAssetSpec& spec,
            size_t budget,
            std::vector<BYTE>& pixels) {
  ComPtr<IWICBitmapDecoder> decoder;
  ComPtr<IWICBitmapFrameDecode> frame;
  ComPtr<IWICFormatConverter> converter;
  UINT width = 0, height = 0;
  if (FAILED(factory->CreateDecoderFromFilename(
          file.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad,
          &decoder)) ||
      FAILED(decoder->GetFrame(0, &frame)) ||
      FAILED(frame->GetSize(&width, &height)) || width != spec.width ||
      height != spec.height)
    return false;
  const size_t bytes = static_cast<size_t>(width) * height * 4;
  if (bytes > budget)
    return false;
  if (FAILED(factory->CreateFormatConverter(&converter)) ||
      FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppPBGRA,
                                   WICBitmapDitherTypeNone, nullptr, 0,
                                   WICBitmapPaletteTypeCustom)))
    return false;
  pixels.resize(bytes);
  return SUCCEEDED(converter->CopyPixels(
      nullptr, width * 4, static_cast<UINT>(bytes), pixels.data()));
}

bool EyePixel(UINT x, UINT y) {
  // Approved registration mask support and explicit stationary landmark guards.
  if ((x >= 1020 && x < 1190 && y >= 375 && y < 650) ||
      (x >= 1235 && x < 1410 && y >= 445 && y < 655) ||
      (x >= 1290 && x < 1530 && y >= 348 && y < 548))
    return false;
  const std::array<std::array<double, 4>, 4> regions{{{{685, 365, 215, 113}},
                                                      {{948, 355, 92, 73}},
                                                      {{1305, 273, 138, 83}},
                                                      {{1525, 331, 155, 118}}}};
  for (size_t i = 0; i < regions.size(); ++i) {
    if ((i == 1 && x >= 1020) || (i == 2 && y >= 353))
      continue;
    const auto& r = regions[i];
    const double dx = (x - r[0] - r[2] / 2) / (r[2] / 2);
    const double dy = (y - r[1] - r[3] / 2) / (r[3] / 2);
    if (dx * dx + dy * dy < 1)
      return true;
  }
  return false;
}

void DrawBitmap(ID2D1DeviceContext* context,
                ID2D1Bitmap1* bitmap,
                const D2D1_RECT_F& destination,
                const D2D1_RECT_F& source,
                float opacity = 1) {
  context->DrawBitmap(bitmap, &destination, opacity,
                      D2D1_INTERPOLATION_MODE_LINEAR, &source, nullptr);
}
}  // namespace

bool PngSkin::Load() {
  const auto& d = descriptor_;
  const fs::path package = PackageRoot(d);
  if (package.empty())
    return false;
  ComPtr<IWICImagingFactory> factory;
  if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr,
                              CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))))
    return false;
  decltype(pixels_) pixels;
  size_t total = 0;
  for (size_t i = 0; i < pixels.size(); ++i) {
    if (!Decode(factory.Get(), package / d.assets[i].path, d.assets[i],
                pixelBudget_ - total, pixels[i]))
      return false;
    total += pixels[i].size();
  }
  pixels_ = std::move(pixels);
  package_ = package.wstring();
  decoded_ = true;
  return true;
}

bool PngSkin::LoadAnimation() {
  const auto& d = descriptor_;
  const auto& specs = EyeTiles();
  const auto& character = d.assets[d.Characters];
  std::ifstream metadata(fs::path(package_) / L"animations" / L"eyes" /
                         L"placement.csv");
  std::string line;
  const auto readLine = [&]() {
    if (!std::getline(metadata, line))
      return false;
    if (!line.empty() && line.back() == '\r')
      line.pop_back();
    return true;
  };
  if (!readLine() || line != "animal,pose,tile_x,tile_y,tile_width,tile_height")
    return false;
  for (const auto& spec : specs) {
    std::ostringstream expected;
    expected << spec.animal << ',' << spec.pose << ',' << spec.x << ','
             << spec.y << ',' << spec.asset.width << ',' << spec.asset.height;
    if (!readLine() || line != expected.str())
      return false;
  }
  if (readLine())
    return false;
  size_t total =
      pixels_[d.Characters].size();  // Reusable working character buffer.
  for (const auto& pixels : pixels_)
    total += pixels.size();
  if (total > pixelBudget_)
    return false;
  ComPtr<IWICImagingFactory> factory;
  if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr,
                              CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))))
    return false;
  decltype(tiles_) tiles;
  for (size_t i = 0; i < specs.size(); ++i) {
    const auto& spec = specs[i];
    if (spec.x + spec.asset.width > character.width ||
        spec.y + spec.asset.height > character.height ||
        !Decode(factory.Get(), fs::path(package_) / spec.asset.path, spec.asset,
                pixelBudget_ - total, tiles[i]))
      return false;
    total += tiles[i].size();
    // Reject altered alpha and any change to stationary pixels in the tile.
    for (UINT y = 0; y < spec.asset.height; ++y)
      for (UINT x = 0; x < spec.asset.width; ++x) {
        const BYTE* base = pixels_[d.Characters].data() +
                           ((spec.y + y) * character.width + spec.x + x) * 4;
        const BYTE* tile = tiles[i].data() + (y * spec.asset.width + x) * 4;
        if (tile[3] != base[3])
          return false;
        if (!EyePixel(spec.x + x, spec.y + y) &&
            std::memcmp(base, tile, 4) != 0)
          return false;
      }
  }
  auto working = pixels_[d.Characters];
  tiles_ = std::move(tiles);
  working_ = std::move(working);
  fox_ = dog_ = EyeState::Closed;
  animationReady_ = true;
  return true;
}

bool PngSkin::LoadSleepy() {
  const auto& character = descriptor_.assets[PngSkinDescriptor::Characters];
  size_t total =
      PersistentBytes() + pixels_[PngSkinDescriptor::Characters].size();
  if (total > pixelBudget_)
    return false;
  ComPtr<IWICImagingFactory> factory;
  if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr,
                              CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))))
    return false;
  decltype(sleepyFrames_) frames;
  const wchar_t* paths[] = {L"animations/registered/stretch_01.png",
                            L"animations/registered/stretch_02.png",
                            L"animations/registered/stretch_03.png"};
  for (size_t i = 0; i < frames.size(); ++i) {
    PngAssetSpec spec{paths[i], character.width, character.height};
    if (!Decode(factory.Get(), fs::path(package_) / paths[i], spec,
                pixelBudget_ - total, frames[i]))
      return false;
    total += frames[i].size();
  }
  auto working = pixels_[PngSkinDescriptor::Characters];
  sleepyFrames_ = std::move(frames);
  working_ = std::move(working);
  sleepyReady_ = true;
  return true;
}

bool PngSkin::SetSleepy(const SleepyCatPose& pose) {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!sleepyReady_)
    return false;
  const bool pixelsChanged = pose.from != sleepyPose_.from ||
                             pose.to != sleepyPose_.to ||
                             pose.mix != sleepyPose_.mix;
  const bool changed = pixelsChanged || pose.breathing != sleepyPose_.breathing;
  sleepyPose_ = pose;
  if (pixelsChanged) {
    const auto& a = pose.from ? sleepyFrames_[pose.from - 1]
                              : pixels_[PngSkinDescriptor::Characters];
    const auto& b = pose.to ? sleepyFrames_[pose.to - 1]
                            : pixels_[PngSkinDescriptor::Characters];
    BlendSleepyPixels(a.data(), b.data(), working_.data(), working_.size(),
                      pose.mix);
    characterDirty_ = true;
    if (!SyncCharacter())
      ClearGpu();
  }
  return changed;
}

D2D1_RECT_F PngSkin::CharacterRect(const RECT& panel,
                                   float dpiScale,
                                   float breathing) const {
  const auto& d = descriptor_;
  const auto& spec = d.assets[d.Characters];
  const float panelScale =
      static_cast<float>(panel.bottom - panel.top) / d.assets[d.Left].height;
  const float characterScale = d.characterWidth * dpiScale / spec.width;
  const float left =
      (panel.left + panel.right - spec.width * characterScale) / 2;
  const float top = panel.top + d.panelTopEdgeY * panelScale -
                    d.pawAnchorY * characterScale * breathing +
                    d.pawOverlap * dpiScale;
  return D2D1::RectF(left, top, left + spec.width * characterScale,
                     top + spec.height * characterScale * breathing);
}

bool PngSkin::HitTestSleepy(const RECT& panel,
                            float dpiScale,
                            POINT point,
                            bool restingRegion) const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!sleepyReady_)
    return false;
  const auto rect =
      CharacterRect(panel, dpiScale, restingRegion ? 1 : sleepyPose_.breathing);
  if (point.x < rect.left || point.x >= rect.right || point.y < rect.top ||
      point.y >= rect.bottom)
    return false;
  const auto& spec = descriptor_.assets[PngSkinDescriptor::Characters];
  const float x = (point.x - rect.left) * spec.width / (rect.right - rect.left);
  const float y = (point.y - rect.top) * spec.height / (rect.bottom - rect.top);
  // Immutable resting alpha avoids pose changes fabricating mouse departures.
  return SleepyAlphaHit(pixels_[PngSkinDescriptor::Characters].data(),
                        spec.width, spec.height, x, y);
}

const std::vector<BYTE>& PngSkin::CharacterPixels() const {
  if (sleepyReady_)
    return working_;
  return animationReady_ &&
                 (fox_ != EyeState::Closed || dog_ != EyeState::Closed)
             ? working_
             : pixels_[PngSkinDescriptor::Characters];
}

bool PngSkin::SyncCharacter() {
  if (!characterDirty_ || !Ready(context_))
    return true;
  const auto& character = descriptor_.assets[PngSkinDescriptor::Characters];
  if (FAILED(bitmaps_[PngSkinDescriptor::Characters]->CopyFromMemory(
          nullptr, CharacterPixels().data(), character.width * 4)))
    return false;
  characterDirty_ = false;
  return true;
}

bool PngSkin::SetEyes(EyeState fox, EyeState dog) {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!animationReady_ || (fox == fox_ && dog == dog_))
    return false;
  fox_ = fox;
  dog_ = dog;
  const auto& character = descriptor_.assets[PngSkinDescriptor::Characters];
  std::memcpy(working_.data(), pixels_[PngSkinDescriptor::Characters].data(),
              working_.size());
  const EyeState states[] = {fox, dog};
  for (size_t animal = 0; animal < 2; ++animal) {
    if (states[animal] == EyeState::Closed)
      continue;
    const size_t index =
        animal * 2 + (states[animal] == EyeState::HalfOpen ? 1 : 0);
    const auto& spec = EyeTiles()[index];
    for (UINT row = 0; row < spec.asset.height; ++row)
      std::memcpy(
          working_.data() + ((spec.y + row) * character.width + spec.x) * 4,
          tiles_[index].data() + row * spec.asset.width * 4,
          spec.asset.width * 4);
  }
  characterDirty_ = true;
  if (!SyncCharacter())
    ClearGpu();  // Refresh recreates the current state from cached CPU pixels.
  return true;
}

size_t PngSkin::PersistentBytes() const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  size_t bytes = working_.size();
  for (const auto& pixels : pixels_)
    bytes += pixels.size();
  for (const auto& tile : tiles_)
    bytes += tile.size();
  for (const auto& frame : sleepyFrames_)
    bytes += frame.size();
  return bytes;
}

bool PngSkin::Prepare(ID2D1DeviceContext* context,
                      bool retryFailed,
                      size_t pixelBudget) {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  pixelBudget_ =
      (std::min)(pixelBudget, PngSkinDescriptor::maximumDecodedBytes);
  if (PersistentBytes() > pixelBudget_)
    return false;
  if (retryFailed && !decoded_)
    attempted_ = false;
  if (!attempted_) {
    attempted_ = true;
    try {
      if (!Load())
        LOG(ERROR) << "PNG skin assets unavailable; using ordinary Weasel";
    } catch (const std::exception& exception) {
      LOG(ERROR) << "PNG skin asset preparation failed: " << exception.what();
    }
  }
  if (retryFailed && !animationReady_ && !sleepyReady_)
    animationAttempted_ = false;
  if (descriptor_.tipsyEyes && decoded_ && !animationAttempted_) {
    animationAttempted_ = true;
    try {
      if (!LoadAnimation())
        LOG(ERROR)
            << "Tipsy Couple eye assets unavailable; keeping static idle";
    } catch (const std::exception& exception) {
      LOG(ERROR) << "Tipsy Couple eye preparation failed: " << exception.what();
    }
  }
  if (IsSleepy() && decoded_ && !animationAttempted_) {
    animationAttempted_ = true;
    try {
      if (!LoadSleepy())
        LOG(ERROR) << "Sleepy animation unavailable; keeping static idle";
    } catch (const std::exception& exception) {
      LOG(ERROR) << "Sleepy animation preparation failed: " << exception.what();
    }
  }
  return decoded_ && Upload(context);
}

void PngSkin::ClearGpu() {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  for (auto& bitmap : bitmaps_)
    bitmap.Reset();
  context_ = nullptr;
}

bool PngSkin::Ready(ID2D1DeviceContext* context) const {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  return context && context_ == context && bitmaps_[0];
}

bool PngSkin::Upload(ID2D1DeviceContext* context) {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (Ready(context))
    return SyncCharacter();
  ClearGpu();
  if (!context || !decoded_)
    return false;
  decltype(bitmaps_) bitmaps;
  const auto& descriptor = descriptor_;
  const auto properties =
      D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_NONE,
                              D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                                                D2D1_ALPHA_MODE_PREMULTIPLIED),
                              96, 96);
  for (size_t i = 0; i < bitmaps.size(); ++i) {
    const auto& spec = descriptor.assets[i];
    if (FAILED(context->CreateBitmap(D2D1::SizeU(spec.width, spec.height),
                                     i == PngSkinDescriptor::Characters
                                         ? CharacterPixels().data()
                                         : pixels_[i].data(),
                                     spec.width * 4, &properties, &bitmaps[i])))
      return false;
  }
  bitmaps_ = std::move(bitmaps);
  context_ = context;
  characterDirty_ = false;
  return true;
}

void PngSkin::Draw(ID2D1DeviceContext* context,
                   const RECT& panel,
                   float dpiScale) {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!Ready(context))
    return;
  const auto& d = descriptor_;
  const float scale =
      static_cast<float>(panel.bottom - panel.top) / d.assets[d.Left].height;
  const float seamLeft = std::round(
      panel.left + (d.assets[d.Left].width - d.leftSliceTrimRight) * scale);
  const float seamRight =
      std::round(panel.right - d.assets[d.Right].width * scale);
  const float x[] = {static_cast<float>(panel.left), seamLeft, seamRight,
                     static_cast<float>(panel.right)};
  for (int slice = 0; slice < 3; ++slice) {
    const int asset = d.Left + slice;
    const auto& spec = d.assets[asset];
    const UINT trimTop = asset == d.Left ? d.leftSliceTrimTop : 0;
    DrawBitmap(context, bitmaps_[asset].Get(),
               D2D1::RectF(x[slice], panel.top + trimTop * scale, x[slice + 1],
                           static_cast<float>(panel.bottom)),
               D2D1::RectF(0, static_cast<float>(trimTop),
                           static_cast<float>(
                               spec.width -
                               (asset == d.Left ? d.leftSliceTrimRight : 0)),
                           static_cast<float>(spec.height)));
  }
  const auto& spec = d.assets[d.Characters];
  DrawBitmap(
      context, bitmaps_[d.Characters].Get(),
      CharacterRect(panel, dpiScale, IsSleepy() ? sleepyPose_.breathing : 1),
      D2D1::RectF(0, 0, static_cast<float>(spec.width),
                  static_cast<float>(spec.height)));
}

void PngSkin::DrawHighlight(ID2D1DeviceContext* context,
                            const RECT& rect,
                            float opacity) {
  std::lock_guard<std::recursive_mutex> lock(mutex_);
  if (!Ready(context) || rect.right <= rect.left || rect.bottom <= rect.top)
    return;
  const auto& d = descriptor_;
  const auto& spec = d.assets[d.Highlight];
  const float scale =
      (std::min)(static_cast<float>(rect.bottom - rect.top) / spec.height,
                 (rect.right - rect.left) /
                     (2 * d.highlightCap + d.highlightMinimumCenter));
  const float cap = d.highlightCap * scale;
  const float top = (rect.top + rect.bottom - spec.height * scale) / 2;
  const float bottom = top + spec.height * scale;
  const float sourceX[] = {0, d.highlightCap, spec.width - d.highlightCap,
                           static_cast<float>(spec.width)};
  const float x[] = {static_cast<float>(rect.left), rect.left + cap,
                     rect.right - cap, static_cast<float>(rect.right)};
  for (int slice = 0; slice < 3; ++slice)
    DrawBitmap(context, bitmaps_[d.Highlight].Get(),
               D2D1::RectF(x[slice], top, x[slice + 1], bottom),
               D2D1::RectF(sourceX[slice], 0, sourceX[slice + 1],
                           static_cast<float>(spec.height)),
               opacity);
}
