#pragma once
#include <Windows.h>
#include <d2d1_1.h>
#include <d2d1_1helper.h>
#include <wrl/client.h>
#include <array>
#include <cstdint>
#include <vector>
#include <string>
#include <mutex>
#include "TipsyEyeAnimation.h"

namespace weasel {
struct PngAssetSpec {
  const wchar_t* path;
  UINT width;
  UINT height;
};

// All source coordinates are pixels; logical dimensions are 96-DPI DIPs.
struct TipsySkinDescriptor {
  enum Asset { Characters, Left, Center, Right, Highlight, Count };
  std::array<PngAssetSpec, Count> assets{
      {{L"characters/couple_idle.png", 2172, 724},
       {L"panel/panel_left.png", 340, 352},
       {L"panel/panel_center.png", 1260, 352},
       {L"panel/panel_right.png", 292, 352},
       {L"panel/candidate_highlight.png", 365, 155}}};
  float characterWidth = 280;
  float pawAnchorY = 640;
  float pawOverlap = 1;
  float panelTopEdgeY = 51;
  float minimumPanelScale = 0.14f;
  float contentInsetY = 70;
  float contentPadding = 4;
  float outerPadding = 8;
  float minimumCenterWidth = 64;
  float highlightCap = 78;
  float highlightMinimumCenter = 1;
  int layoutPassLimit = 24;
  int maximumWindowExtent = 16384;
  size_t maximumDecodedBytes = 32 * 1024 * 1024;
};
const TipsySkinDescriptor& TipsyDescriptor();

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
  // Preparation is called from Refresh, never from ordinary painting.
  bool Prepare(ID2D1DeviceContext* context, bool retryFailed);
  bool Upload(ID2D1DeviceContext* context);
  bool Ready(ID2D1DeviceContext* context) const;
  void ClearGpu();
  bool AnimationReady() const {
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    return animationReady_;
  }
  bool SetEyes(EyeState fox, EyeState dog);
  void ResetEyes() { SetEyes(EyeState::Closed, EyeState::Closed); }
  void Draw(ID2D1DeviceContext* context, const RECT& panel, float dpiScale);
  void DrawHighlight(ID2D1DeviceContext* context,
                     const RECT& rect,
                     float opacity);

 private:
  mutable std::recursive_mutex mutex_;
  bool Load();
  bool LoadAnimation();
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
  std::array<std::vector<BYTE>, TipsySkinDescriptor::Count> pixels_;
  std::array<Microsoft::WRL::ComPtr<ID2D1Bitmap1>, TipsySkinDescriptor::Count>
      bitmaps_;
};
}  // namespace weasel
