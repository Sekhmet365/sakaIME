#pragma once
#include <Windows.h>
#include <d2d1_1.h>
#include <d2d1_1helper.h>
#include <wrl/client.h>
#include <array>
#include <cstdint>
#include <cwchar>
#include <vector>
#include <string>
#include <mutex>
#include "TipsyEyeAnimation.h"
#include "SleepyCatAnimation.h"

namespace weasel {
struct PngAssetSpec {
  const wchar_t* path;
  UINT width;
  UINT height;
};

// All source coordinates are pixels; logical dimensions are 96-DPI DIPs.
struct PngSkinDescriptor {
  enum Asset { Characters, Left, Center, Right, Highlight, Count };
  const wchar_t* packageDirectory;
  bool tipsyEyes;
  std::array<PngAssetSpec, Count> assets;
  float characterWidth;
  float pawAnchorY;
  float pawOverlap;
  float panelTopEdgeY;
  float minimumPanelScale;
  float contentInsetY;
  float contentPadding;
  float outerPadding;
  float minimumCenterWidth;
  float highlightCap;
  float highlightMinimumCenter;
  int layoutPassLimit;
  int maximumWindowExtent;
  // Remove a transparent source gutter without changing original PNG bytes.
  UINT leftSliceTrimRight = 0;
  UINT leftSliceTrimTop = 0;
  // Fixed reservation for the complete animated canvas; never varies per tick.
  float maximumCharacterScaleY = 1;
  // Aggregate persistent pixel cap shared by both caches in each D2D.
  static constexpr size_t maximumDecodedBytes = 32 * 1024 * 1024;
};
const PngSkinDescriptor& TipsyDescriptor();
const PngSkinDescriptor& SleepyDescriptor();

struct EyeTileSpec {
  PngAssetSpec asset;
  UINT x, y;
  const char* animal;
  const char* pose;
};
inline const std::array<EyeTileSpec, 4>& EyeTiles() {
  static const std::array<EyeTileSpec, 4> tiles{
      {{{L"animations/eyes/fox_open.png", 355, 123}, 685, 355, "fox", "open"},
       {{L"animations/eyes/fox_halfclosed.png", 355, 123},
        685,
        355,
        "fox",
        "halfclosed"},
       {{L"animations/eyes/dog_open.png", 375, 176}, 1305, 273, "dog", "open"},
       {{L"animations/eyes/dog_halfclosed.png", 375, 176},
        1305,
        273,
        "dog",
        "halfclosed"}}};
  return tiles;
}

class PngSkin {
 public:
  explicit PngSkin(const PngSkinDescriptor& descriptor = TipsyDescriptor())
      : descriptor_(descriptor) {}
  const PngSkinDescriptor& Descriptor() const { return descriptor_; }
  // Preparation is called from Refresh, never from ordinary painting.
  bool Prepare(ID2D1DeviceContext* context,
               bool retryFailed,
               size_t pixelBudget = PngSkinDescriptor::maximumDecodedBytes);
  size_t PersistentBytes() const;
  bool Upload(ID2D1DeviceContext* context);
  bool Ready(ID2D1DeviceContext* context) const;
  void ClearGpu();
  bool AnimationReady() const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return animationReady_;
  }
  bool SleepyReady() const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return sleepyReady_;
  }
  bool SetSleepy(const SleepyCatPose& pose);
  void ResetSleepy() { SetSleepy(SleepyCatPose{}); }
  bool HitTestSleepy(const RECT& panel,
                     float dpiScale,
                     POINT point,
                     bool restingRegion) const;
  bool SetEyes(EyeState fox, EyeState dog);
  void ResetEyes() { SetEyes(EyeState::Closed, EyeState::Closed); }
  void Draw(ID2D1DeviceContext* context, const RECT& panel, float dpiScale);
  void DrawHighlight(ID2D1DeviceContext* context,
                     const RECT& rect,
                     float opacity);

 private:
  const PngSkinDescriptor descriptor_;
  size_t pixelBudget_ = PngSkinDescriptor::maximumDecodedBytes;
  mutable std::recursive_mutex mutex_;
  bool Load();
  bool LoadAnimation();
  bool LoadSleepy();
  bool IsSleepy() const {
    return std::wcscmp(descriptor_.packageDirectory, L"sleepy_cat") == 0;
  }
  D2D1_RECT_F CharacterRect(const RECT& panel,
                            float dpiScale,
                            float breathing) const;
  bool sleepyReady_ = false;
  SleepyCatPose sleepyPose_;
  std::array<std::vector<BYTE>, 3> sleepyFrames_;
  bool SyncCharacter();
  const std::vector<BYTE>& CharacterPixels() const;
  std::wstring package_;
  bool animationAttempted_ = false;
  bool animationReady_ = false;
  bool characterDirty_ = false;
  EyeState fox_ = EyeState::Closed, dog_ = EyeState::Closed;
  std::array<std::vector<BYTE>, 4> tiles_;
  std::vector<BYTE> working_;
  bool attempted_ = false;
  bool decoded_ = false;
  ID2D1DeviceContext* context_ = nullptr;
  std::array<std::vector<BYTE>, PngSkinDescriptor::Count> pixels_;
  std::array<Microsoft::WRL::ComPtr<ID2D1Bitmap1>, PngSkinDescriptor::Count>
      bitmaps_;
};
}  // namespace weasel
