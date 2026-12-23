#include "IntervalSelectionActivity.h"

#include <FontCacheManager.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>
#include <utility>

#include "CrossPointSettings.h"
#include "SdCardFontSystem.h"
#include "components/SliderValue.h"
#include "components/TouchActionButtons.h"
#include "components/TouchHeaderBackButton.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/InputReleaseGuard.h"

namespace {
constexpr int TOUCH_STEP_BUTTON_SIZE = 56;
constexpr int TOUCH_STEP_BUTTON_GAP = 32;
constexpr int TOUCH_STEP_LABEL_HEIGHT = 56;

bool contains(const Rect& rect, const int x, const int y) {
  return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

void formatCompactSeconds(const int seconds, char* buf, const size_t len) {
  if (seconds < 60) {
    snprintf(buf, len, "%ds", seconds);
  } else if (seconds % 60 == 0) {
    snprintf(buf, len, "%dm", seconds / 60);
  } else {
    snprintf(buf, len, "%dm %ds", seconds / 60, seconds % 60);
  }
}
}  // namespace

IntervalSelectionActivity::IntervalSelectionActivity(
    GfxRenderer& renderer, MappedInputManager& mappedInput, const char* activityName, const StrId titleId,
    const int initialValue, const int minValue, const int maxValue, const int smallStep, const int largeStep,
    const StrId valueFormatId, const bool readerActivity, const bool allowPowerAsConfirm,
    const bool ignoreInitialConfirmRelease, const bool showPercentValue, const StrId maxBoundaryLabelId,
    const bool showTouchHeaderBackButton, ValueFormatter valueFormatter, const bool useReaderSlider,
    const ReaderPreviewSetting readerPreviewSetting)
    : Activity(activityName, renderer, mappedInput),
      titleId(titleId),
      valueFormatId(valueFormatId),
      maxBoundaryLabelId(maxBoundaryLabelId),
      value(initialValue),
      minValue(minValue),
      maxValue(maxValue),
      smallStep(smallStep),
      largeStep(largeStep),
      readerActivity(readerActivity),
      allowPowerAsConfirm(allowPowerAsConfirm),
      ignoreConfirmRelease(ignoreInitialConfirmRelease),
      showPercentValue(showPercentValue),
      showTouchHeaderBackButton(showTouchHeaderBackButton),
      valueFormatter(valueFormatter),
      useReaderSlider(useReaderSlider),
      readerPreviewSetting(readerPreviewSetting) {}

int IntervalSelectionActivity::clampedValue(const int candidate) const {
  return std::clamp(candidate, minValue, maxValue);
}

void IntervalSelectionActivity::formatValue(char* const buf, const size_t len) const {
  if (valueFormatter != nullptr) {
    valueFormatter(value, buf, len);
  } else if (maxBoundaryLabelId != StrId::STR_NONE_OPT && value == maxValue) {
    snprintf(buf, len, "%s", I18N.get(maxBoundaryLabelId));
  } else if (showPercentValue) {
    snprintf(buf, len, "%d%%", value);
  } else if (valueFormatId == StrId::STR_SECONDS_VALUE_FORMAT) {
    formatCompactSeconds(value, buf, len);
  } else if (valueFormatId != StrId::STR_NONE_OPT) {
    snprintf(buf, len, I18N.get(valueFormatId), static_cast<unsigned int>(value));
  } else {
    snprintf(buf, len, "%d", value);
  }
}

void IntervalSelectionActivity::onEnter() {
  Activity::onEnter();
  if (readerPreviewSetting != ReaderPreviewSetting::None) {
    previewModel = makeUniqueNoThrow<SampleReaderPreviewModel>();
    if (!previewModel || !previewModel->captureParagraph(READER_PREVIEW_PARAGRAPH)) {
      LOG_ERR("INTV", "Could not prepare reader settings preview");
      previewModel.reset();
    }
    RenderLock lock;
    sdFontSystem.ensureLoaded(renderer);
    if (auto* fcm = renderer.getFontCacheManager(); previewModel && fcm) {
      // Cold SD bitmap fonts need their glyphs prepared before measuring or drawing the sample.
      const char* previewText = READER_PREVIEW_PARAGRAPH;
      std::unique_ptr<char[]> guideText;
      if (SETTINGS.guideReadingEnabled) {
        constexpr char guideDot[] = "\xc2\xb7";
        constexpr size_t guideTextSize = sizeof(READER_PREVIEW_PARAGRAPH) + sizeof(guideDot) - 1;
        // Keep the combined paragraph off the activity's limited stack; free it after prewarming.
        guideText = makeUniqueNoThrow<char[]>(guideTextSize);
        if (guideText) {
          snprintf(guideText.get(), guideTextSize, "%s%s", READER_PREVIEW_PARAGRAPH, guideDot);
          previewText = guideText.get();
        } else {
          LOG_ERR("INTV", "Could not allocate guide reading preview text");
        }
      }
      const uint8_t styles = SETTINGS.focusReadingEnabled ? 0x03 : 0x01;
      if (!fcm->prewarmCache(SETTINGS.getReaderFontId(), previewText, styles)) {
        LOG_ERR("INTV", "Could not prepare reader settings preview glyphs");
      }
    }
  }
  ignoreConfirmRelease = ignoreConfirmRelease || mappedInput.isPressed(MappedInputManager::Button::Confirm);
  ignoreBackRelease = mappedInput.isPressed(MappedInputManager::Button::Back);
  ignorePowerRelease = mappedInput.isPressed(MappedInputManager::Button::Power);
  value = clampedValue(value);
  requestUpdate();
}

void IntervalSelectionActivity::onExit() {
  previewModel.reset();
  Activity::onExit();
}

void IntervalSelectionActivity::adjustValue(const int delta) {
  value = clampedValue(value + delta);
  requestUpdate();
}

void IntervalSelectionActivity::drawStepHintLine(const int y, const StrId labelId, const int step) {
  char stepText[24];
  if (valueFormatId != StrId::STR_NONE_OPT) {
    snprintf(stepText, sizeof(stepText), I18N.get(valueFormatId), static_cast<unsigned int>(step));
  } else {
    snprintf(stepText, sizeof(stepText), "%d", step);
  }
  char line[64];
  snprintf(line, sizeof(line), "%s: %s", I18N.get(labelId), stepText);
  renderer.drawCenteredText(SMALL_FONT_ID, y, line, true);
}

void IntervalSelectionActivity::renderReaderPreview(const Rect& area) {
  if (readerPreviewSetting == ReaderPreviewSetting::None || area.width <= 0 || area.height <= 0) return;
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int labelHeight = renderer.getTextHeight(UI_10_FONT_ID);
  const bool isMarginPreview = readerPreviewSetting == ReaderPreviewSetting::VerticalMargin ||
                               readerPreviewSetting == ReaderPreviewSetting::HorizontalMargin;
  // Margin previews measure from the header bottom, without an extra UI gap.
  const int topPadding = isMarginPreview ? 0 : metrics.verticalSpacing + metrics.previewPadding;
  const int textHeight = area.height - labelHeight - topPadding - metrics.previewPadding - 4;
  if (textHeight <= 0) return;
  const int labelY = area.y + area.height - metrics.previewPadding - labelHeight;
  renderer.drawLine(area.x, labelY - 4, area.x + area.width - 1, labelY - 4);
  renderer.drawText(UI_10_FONT_ID, area.x + metrics.previewPadding, labelY, tr(STR_PREVIEW));
  if (!previewModel) {
    renderer.drawCenteredText(UI_12_FONT_ID, area.y + area.height / 2, tr(STR_PREVIEW_UNAVAILABLE));
    return;
  }

  const int fontId = SETTINGS.getReaderFontId();
  const uint8_t lineHeight = readerPreviewSetting == ReaderPreviewSetting::LineSpacing
                                 ? CrossPointSettings::clampedLineHeightPercent(static_cast<uint8_t>(value))
                                 : SETTINGS.lineHeightPercent;
  const uint8_t wordSpacing =
      readerPreviewSetting == ReaderPreviewSetting::WordSpacing ? WordSpacing::fromSlider(value) : SETTINGS.wordSpacing;
  const int marginX =
      readerPreviewSetting == ReaderPreviewSetting::HorizontalMargin ? value : SETTINGS.screenMarginHorizontal;
  const int marginVertical =
      readerPreviewSetting == ReaderPreviewSetting::VerticalMargin ? value : SETTINGS.screenMarginVertical;
  const int marginY = marginVertical * textHeight / std::max(1, static_cast<int>(renderer.getScreenHeight()));
  const int left = area.x + metrics.previewPadding + marginX;
  const int top = area.y + topPadding + marginY;
  const int width = std::max(1, area.width - metrics.previewPadding * 2 - marginX * 2);
  const int height = std::max(0, textHeight - marginY * 2);
  renderer.beginTextClip(left, top, width, height);
  previewModel->renderText(
      renderer, fontId, left, top, width, lineHeight, wordSpacing, SETTINGS.paragraphAlignment,
      SETTINGS.focusReadingEnabled, SETTINGS.guideReadingEnabled, true, top + height,
      CrossPointSettings::characterSpacingLevel(
          readerPreviewSetting == ReaderPreviewSetting::CharacterSpacing ? value : SETTINGS.characterSpacing),
      SETTINGS.ruledLines);
  renderer.endTextClip();
}

Rect IntervalSelectionActivity::pickerHeaderRect() const {
  Rect header = showTouchHeaderBackButton ? TouchHeaderBackButton::headerRect(renderer, mappedInput)
                                          : TouchHeaderBackButton::standardHeaderRect(renderer);
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  header.x = safe.x;
  header.width = safe.width;
  return header;
}

IntervalSelectionLayout IntervalSelectionActivity::legacyLayout() const {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const Rect header = pickerHeaderRect();
  const int gap = std::max(4, metrics.verticalSpacing);
  const int top = std::max(safe.y, header.y + header.height) + gap;
  const int bottom = (safe.y + safe.height) - gap;
  const int stepsHeight = 2 * renderer.getLineHeight(SMALL_FONT_ID) + 4;
  return intervalSelectionLayout(top, bottom, renderer.getLineHeight(UI_12_FONT_ID), stepsHeight, gap,
                                 readerPreviewSetting != ReaderPreviewSetting::None);
}

Rect IntervalSelectionActivity::legacyBarRect() const {
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  const int width = std::min(360, std::max(0, safe.width - 40));
  return Rect{safe.x + (safe.width - width) / 2, legacyLayout().barY, width, IntervalSelectionLayout::barHeight};
}

void IntervalSelectionActivity::loop() {
  if (InputReleaseGuard::consumeInitialRelease(mappedInput, MappedInputManager::Button::Back, ignoreBackRelease) ||
      InputReleaseGuard::consumeInitialRelease(mappedInput, MappedInputManager::Button::Power, ignorePowerRelease)) {
    return;
  }
  if (ignoreConfirmRelease) {
    (void)InputReleaseGuard::consumeInitialRelease(mappedInput, MappedInputManager::Button::Confirm,
                                                   ignoreConfirmRelease);
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    ActivityResult result;
    result.isCancelled = true;
    setResult(std::move(result));
    finish();
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    setResult(IntervalResult{static_cast<uint32_t>(value)});
    finish();
    return;
  }

  // Back cancels on release, but a front-button remap can also expose its
  // press as a directional input. Let the pending cancel own the entire hold
  // so it cannot adjust the value before the release exits.
  if (mappedInput.isPressed(MappedInputManager::Button::Back)) {
    return;
  }

  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Left}, [this] { adjustValue(-smallStep); });
  buttonNavigator.onPressAndContinuous({MappedInputManager::Button::Right}, [this] { adjustValue(smallStep); });

  buttonNavigator.onPressAndContinuous({mappedInput.sliderIncreaseButton()}, [this] { adjustValue(largeStep); });
  buttonNavigator.onPressAndContinuous({mappedInput.sliderDecreaseButton()}, [this] { adjustValue(-largeStep); });
}

void IntervalSelectionActivity::render(RenderLock&&) {
  renderer.clearScreen();

  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect safe = UITheme::getInstance().getScreenSafeArea(renderer, true, false);

  const Rect header = pickerHeaderRect();
  GUI.drawHeader(renderer, header, I18N.get(titleId), nullptr, readerActivity);

  char formattedValue[32] = {};
  formatValue(formattedValue, sizeof(formattedValue));

  const bool hasButtonReaderPreview = readerPreviewSetting != ReaderPreviewSetting::None;
  const auto layout = legacyLayout();
  const Rect bar = legacyBarRect();
  const int valueY = layout.valueY;
  const int barY = bar.y;
  const int barX = bar.x;
  const int barWidth = bar.width;
  const int barHeight = bar.height;
  if (layout.visible && barWidth >= 8) {
    renderer.drawCenteredText(UI_12_FONT_ID, valueY, formattedValue, true, EpdFontFamily::BOLD);

    renderer.drawRect(barX, barY, barWidth, barHeight);

    const int range = std::max(1, maxValue - minValue);
    const int fillWidth = (barWidth - 4) * (value - minValue) / range;
    if (fillWidth > 0) {
      renderer.fillRect(barX + 2, barY + 2, fillWidth, barHeight - 4);
    }

    const int knobX = std::max(barX + 2, barX + 2 + fillWidth - 2);
    renderer.fillRect(knobX, barY - 4, 4, barHeight + 8, true);

    if (hasButtonReaderPreview) {
      const int previewTop = header.y + header.height;
      const int previewBottom = valueY - metrics.verticalSpacing;
      renderReaderPreview(Rect{safe.x, previewTop, safe.width, std::max(0, previewBottom - previewTop)});
    }
  }

  // Two-line step hint: front buttons do the small step, side buttons the large step. Built from
  // separate label + value strings (rather than splitting one localized sentence) so the layout
  // doesn't depend on translators preserving a hidden separator.
  if (layout.showSteps) {
    drawStepHintLine(layout.stepsY, StrId::STR_FRONT_BUTTONS, smallStep);
    drawStepHintLine(layout.stepsY + renderer.getLineHeight(SMALL_FONT_ID) + 4, StrId::STR_SIDE_BUTTONS, largeStep);
  }

  char decreaseLabel[12];
  char increaseLabel[12];
  snprintf(decreaseLabel, sizeof(decreaseLabel), "%+d", -smallStep);
  snprintf(increaseLabel, sizeof(increaseLabel), "%+d", smallStep);
  const auto labels =
      mappedInput.mapLabels(mappedInput.withBackArrow(tr(STR_BACK)), tr(STR_SELECT), decreaseLabel, increaseLabel);
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4, readerActivity);

  renderer.displayBuffer();
}
