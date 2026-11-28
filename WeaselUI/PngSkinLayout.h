#pragma once
#include "HorizontalLayout.h"

namespace weasel {
// HorizontalLayout still owns every text and hit-test rectangle.
class PngSkinLayout : public HorizontalLayout {
 public:
  using HorizontalLayout::HorizontalLayout;
  void DoLayout() override;
  bool valid() const { return valid_; }

 private:
  bool valid_ = false;
};
}  // namespace weasel
