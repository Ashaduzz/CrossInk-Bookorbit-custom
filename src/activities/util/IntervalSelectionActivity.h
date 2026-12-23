#pragma once

#include <I18n.h>

#include <cstddef>
#include <memory>

#include "IntervalSelectionLayout.h"
#include "MappedInputManager.h"
#include "activities/Activity.h"
#include "activities/reader/TouchReaderPreviewModel.h"
#include "components/themes/BaseTheme.h"
#include "util/ButtonNavigator.h"

class GfxRenderer;

class IntervalSelectionActivity final : public Activity {
 public:
#ifdef SIMULATOR
  friend struct SliderOrientationSmokeTest;
#endif
  using ValueFormatter = void (*)(int value, char* buf, size_t len);
  enum class ReaderPreviewSetting : uint8_t {
    None,
    LineSpacing,
    WordSpacing,
    CharacterSpacing,
    VerticalMargin,
    HorizontalMargin
  };

  explicit IntervalSelectionActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, const char* activityName,
                                     StrId titleId, int initialValue, int minValue, int maxValue, int smallStep,
                                     int largeStep, StrId valueFormatId = StrId::STR_NONE_OPT,
                                     bool readerActivity = false, bool allowPowerAsConfirm = false,
                                     bool ignoreInitialConfirmRelease = false, bool showPercentValue = false,
                                     StrId maxBoundaryLabelId = StrId::STR_NONE_OPT,
                                     bool showTouchHeaderBackButton = false, ValueFormatter valueFormatter = nullptr,
                                     bool useReaderSlider = false,
                                     ReaderPreviewSetting readerPreviewSetting = ReaderPreviewSetting::None);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool isReaderActivity() const override { return readerActivity; }
  bool allowPowerAsConfirmInReaderMode() const override { return allowPowerAsConfirm; }

 private:
  StrId titleId;
  StrId valueFormatId;
  StrId maxBoundaryLabelId;
  int value;
  int minValue;
  int maxValue;
  int smallStep;
  int largeStep;
  bool readerActivity;
  bool allowPowerAsConfirm;
  bool ignoreConfirmRelease;
  bool ignoreBackRelease = false;
  bool ignorePowerRelease = false;
  bool showPercentValue;
  bool showTouchHeaderBackButton;
  ValueFormatter valueFormatter;
  bool useReaderSlider;
  ReaderPreviewSetting readerPreviewSetting;
  std::unique_ptr<SampleReaderPreviewModel> previewModel;
  Rect readerPreviewArea{};
  bool draggingBar = false;
  ButtonNavigator buttonNavigator;

  Rect pickerHeaderRect() const;
  Rect legacyBarRect() const;
  IntervalSelectionLayout legacyLayout() const;
  void formatValue(char* buf, size_t len) const;

  void adjustValue(int delta);
  int clampedValue(int candidate) const;
  void drawStepHintLine(int y, StrId labelId, int step);
  void renderReaderPreview(const Rect& area);
};
