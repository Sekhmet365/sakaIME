#include "PngSkinLayout.h"
#include "PngSkin.h"
#include <algorithm>
#include <cmath>

using namespace weasel;

void PngSkinLayout::DoLayout() {
  valid_ = false;
  const auto& d = _pD2D->PngForSkin(_style.animated_skin).Descriptor();
  const float dpi = _pD2D->m_dpiScaleLayout;
  const int originalX = real_margin_x;
  const int originalY = real_margin_y;
  const int originalMinWidth = _style.min_width;
  const int originalMaxWidth = _style.max_width;
  float scale = d.minimumPanelScale * dpi;
  // Enforce the descriptor floor even when short text needs less height.
  _style.min_height =
      (std::max)(_style.min_height,
                 static_cast<int>(std::ceil(d.assets[d.Left].height * scale)));
  for (int pass = 0; pass < d.layoutPassLimit; ++pass) {
    real_margin_x = (std::max)(
        originalX, static_cast<int>(std::ceil(d.assets[d.Left].width * scale +
                                              d.contentPadding * dpi)));
    real_margin_y = (std::max)(
        originalY, static_cast<int>(std::ceil(d.contentInsetY * scale +
                                              d.contentPadding * dpi)));
    _style.min_width = (std::max)(
        {originalMinWidth,
         static_cast<int>(
             std::ceil((d.characterWidth + 2 * d.outerPadding) * dpi)) +
             offsetX,
         2 * real_margin_x +
             static_cast<int>(std::ceil(d.minimumCenterWidth * dpi))});
    _style.max_width = originalMaxWidth > 0
                           ? (std::max)(originalMaxWidth, _style.min_width)
                           : 0;
    // Reuse measurement, wrapping, paging, round-info and hit-test
    // calculations.
    HorizontalLayout::DoLayout();
    if (_contentSize.cx > d.maximumWindowExtent ||
        _contentSize.cy > d.maximumWindowExtent)
      return;
    const float nextScale =
        static_cast<float>(_contentRect.Height()) / d.assets[d.Left].height;
    const int nextX = (std::max)(
        originalX,
        static_cast<int>(std::ceil(d.assets[d.Left].width * nextScale +
                                   d.contentPadding * dpi)));
    const int nextY = (std::max)(
        originalY, static_cast<int>(std::ceil(d.contentInsetY * nextScale +
                                              d.contentPadding * dpi)));
    if (nextScale >= d.minimumPanelScale * dpi && nextX <= real_margin_x &&
        nextY <= real_margin_y) {
      const float characterScale =
          d.characterWidth * dpi / d.assets[d.Characters].width;
      const int reserve = (std::max)(
          0, static_cast<int>(std::ceil(
                 d.pawAnchorY * characterScale * d.maximumCharacterScaleY -
                 d.panelTopEdgeY * nextScale - d.pawOverlap * dpi)));
      // Translate all geometry together, including precomputed preedit spans.
      CRect* rects[] = {
          &_preeditRect,       &_auxiliaryRect,    &_highlightRect,
          &_statusIconRect,    &_bgRect,           &_contentRect,
          &_prePageRect,       &_nextPageRect,     &_preeditBeforeRect,
          &_preeditHiliteRect, &_preeditAfterRect, &_auxBeforeRect,
          &_auxHiliteRect,     &_auxAfterRect};
      for (auto rect : rects)
        rect->OffsetRect(0, reserve);
      for (int i = 0; i < candidates_count; ++i) {
        _candidateRects[i].OffsetRect(0, reserve);
        _candidateLabelRects[i].OffsetRect(0, reserve);
        _candidateTextRects[i].OffsetRect(0, reserve);
        _candidateCommentRects[i].OffsetRect(0, reserve);
      }
      _contentSize.cy += reserve;
      const float characterBottom =
          _contentRect.top + d.panelTopEdgeY * nextScale +
          (d.assets[d.Characters].height - d.pawAnchorY) * characterScale *
              d.maximumCharacterScaleY +
          d.pawOverlap * dpi;
      _contentSize.cy = (std::max)(
          _contentSize.cy, static_cast<LONG>(std::ceil(characterBottom)));
      valid_ = _contentSize.cy <= d.maximumWindowExtent;
      return;
    }
    scale = (std::max)(scale, nextScale);
  }
  // A pathological layout must not activate partially prepared skin geometry.
}
