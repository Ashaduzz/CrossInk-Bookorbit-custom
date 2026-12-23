#include "SettingsList.h"

#include "sync/DocumentMatching.h"
#include "util/ImageDisplayMode.h"

// Stream one descriptor at a time for persistence. No process-lifetime catalog,
// and saving settings never needs a full temporary UI list.
void forEachBaseSetting(SettingVisitor visitor, void* context) {
  const auto add = [visitor, context](SettingInfo setting) { visitor(std::move(setting), context); };
  // --- Display ---
  {
    auto sleepScreen = buildSleepScreenSetting();
    removeEnumRawValue(sleepScreen, static_cast<uint8_t>(CrossPointSettings::MINIMAL_STATS_SLEEP));
    add(std::move(sleepScreen));
  }
  add(SettingInfo::Enum(StrId::STR_SLEEP_COVER_MODE, &CrossPointSettings::sleepScreenCoverMode,
                        {StrId::STR_FIT, StrId::STR_CROP}, "sleepScreenCoverMode", StrId::STR_CAT_DISPLAY));
  add(SettingInfo::Enum(StrId::STR_SLEEP_COVER_FILTER, &CrossPointSettings::sleepScreenCoverFilter,
                        {StrId::STR_NONE_OPT, StrId::STR_FILTER_CONTRAST, StrId::STR_INVERTED},
                        "sleepScreenCoverFilter", StrId::STR_CAT_DISPLAY));
  add(SettingInfo::Toggle(StrId::STR_QUICK_RESUME_TIMEOUT, &CrossPointSettings::quickResumeSleepScreen,
                          "quickResumeSleepScreen", StrId::STR_CAT_DISPLAY));
  add(SettingInfo::Enum(StrId::STR_HIDE_CLOCK, &CrossPointSettings::hideClock,
                        {StrId::STR_NEVER, StrId::STR_IN_READER, StrId::STR_ALWAYS}, "hideClock",
                        StrId::STR_CAT_DISPLAY)
          .withEnumRawValues({CrossPointSettings::HIDE_CLOCK_NEVER, CrossPointSettings::HIDE_CLOCK_IN_READER,
                              CrossPointSettings::HIDE_CLOCK_ALWAYS}));
  add(SettingInfo::Enum(StrId::STR_REFRESH_FREQ, &CrossPointSettings::refreshFrequency,
                        {StrId::STR_PAGES_1, StrId::STR_PAGES_5, StrId::STR_PAGES_10, StrId::STR_PAGES_15,
                         StrId::STR_PAGES_30, StrId::STR_NEVER},
                        "refreshFrequency", StrId::STR_CAT_DISPLAY)
          .withEnumRawValues({CrossPointSettings::REFRESH_1, CrossPointSettings::REFRESH_5,
                              CrossPointSettings::REFRESH_10, CrossPointSettings::REFRESH_15,
                              CrossPointSettings::REFRESH_30, CrossPointSettings::REFRESH_NEVER}));
  add(SettingInfo::Toggle(StrId::STR_READER_DARK_MODE, &CrossPointSettings::screenInverted, "screenInverted",
                          StrId::STR_CAT_DISPLAY));
  add(SettingInfo::Enum(StrId::STR_UI_SCALE, &CrossPointSettings::uiScale, {StrId::STR_SMALL, StrId::STR_LARGE},
                        "uiScale", StrId::STR_CAT_DISPLAY)
          .withEnumRawValues({CrossPointSettings::UI_SCALE_SMALL, CrossPointSettings::UI_SCALE_LARGE}));
  add(SettingInfo::Toggle(StrId::STR_LIBRARY_USE_METADATA, &CrossPointSettings::libraryUseMetadata,
                          "libraryUseMetadata", StrId::STR_CAT_DISPLAY));

  // --- Reader ---
  // Built-in font-family entry. Replaced per-call with a registry-aware
  // version when SD fonts are installed.
  add(SettingInfo::Enum(StrId::STR_FONT_FAMILY, &CrossPointSettings::fontFamily,
                        {StrId::STR_LEXEND_DECA, StrId::STR_BITTER}, "fontFamily", StrId::STR_CAT_READER));
  add(buildBuiltinFontSizeSetting());
  add(SettingInfo::Enum(StrId::STR_SD_FONT_SIZE_RANGE, &CrossPointSettings::sdFontSizeRange,
                        {StrId::STR_FONT_RANGE_TEENSY, StrId::STR_FONT_RANGE_TINY, StrId::STR_FONT_RANGE_XLARGE,
                         StrId::STR_FONT_RANGE_ALL},
                        "sdFontSizeRange", StrId::STR_CAT_READER)
          .withEnumRawValues({CrossPointSettings::SD_FONT_RANGE_TEENSY, CrossPointSettings::SD_FONT_RANGE_TINY,
                              CrossPointSettings::SD_FONT_RANGE_XLARGE, CrossPointSettings::SD_FONT_RANGE_ALL}));
  add(SettingInfo::Value(StrId::STR_LINE_SPACING, &CrossPointSettings::lineHeightPercent,
                         {CrossPointSettings::MIN_LINE_HEIGHT_PERCENT, CrossPointSettings::MAX_LINE_HEIGHT_PERCENT,
                          CrossPointSettings::LINE_HEIGHT_PERCENT_STEP},
                         "lineHeightPercent", StrId::STR_CAT_READER));
  add(SettingInfo::Value(StrId::STR_WORD_SPACING, &CrossPointSettings::wordSpacing,
                         {0, CrossPointSettings::MAX_WORD_SPACING, 1}, "wordSpacing", StrId::STR_CAT_READER));
  add(SettingInfo::Value(StrId::STR_CHARACTER_SPACING, &CrossPointSettings::characterSpacing,
                         {0, CrossPointSettings::MAX_CHARACTER_SPACING, 1}, "characterSpacing", StrId::STR_CAT_READER));
  add(SettingInfo::Enum(
          StrId::STR_ORIENTATION, &CrossPointSettings::orientation,
          {StrId::STR_PORTRAIT, StrId::STR_LANDSCAPE_CW, StrId::STR_LANDSCAPE_CCW, StrId::STR_ORIENTATION_INVERTED},
          "orientation", StrId::STR_CAT_READER)
          .withEnumRawValues({CrossPointSettings::PORTRAIT, CrossPointSettings::LANDSCAPE_CW,
                              CrossPointSettings::LANDSCAPE_CCW, CrossPointSettings::INVERTED}));
  add(SettingInfo::Submenu(StrId::STR_SCREEN_MARGIN, SettingAction::ScreenMargin));
  add(SettingInfo::Value(StrId::STR_TOP_BOTTOM, &CrossPointSettings::screenMarginVertical,
                         {CrossPointSettings::MIN_SCREEN_MARGIN, CrossPointSettings::MAX_SCREEN_MARGIN,
                          CrossPointSettings::SCREEN_MARGIN_SMALL_STEP},
                         "screenMarginVertical", StrId::STR_CAT_READER));
  add(SettingInfo::Value(StrId::STR_LEFT_RIGHT, &CrossPointSettings::screenMarginHorizontal,
                         {CrossPointSettings::MIN_SCREEN_MARGIN, CrossPointSettings::MAX_SCREEN_MARGIN,
                          CrossPointSettings::SCREEN_MARGIN_SMALL_STEP},
                         "screenMarginHorizontal", StrId::STR_CAT_READER));
  add(SettingInfo::Toggle(StrId::STR_PUBLISHER_PAGE_NUMBERS, &CrossPointSettings::publisherPageNumbers,
                          "publisherPageNumbers", StrId::STR_CAT_READER));
  add(SettingInfo::Enum(
      StrId::STR_PARA_ALIGNMENT, &CrossPointSettings::paragraphAlignment,
      {StrId::STR_JUSTIFY, StrId::STR_DIR_LEFT, StrId::STR_CENTER, StrId::STR_DIR_RIGHT, StrId::STR_BOOK_S_STYLE},
      "paragraphAlignment", StrId::STR_CAT_READER));
#if CROSSINK_SCALABLE_FONTS
  add(SettingInfo::Enum(StrId::STR_PUBLISHER_FONTS, &CrossPointSettings::publisherFonts,
                        {StrId::STR_OFF, StrId::STR_PUBLISHER_FONTS_ACCENTS, StrId::STR_PUBLISHER_FONTS_ALL},
                        "publisherFonts", StrId::STR_CAT_READER));
#endif
  add(SettingInfo::Toggle(StrId::STR_EMBEDDED_STYLE, &CrossPointSettings::embeddedStyle, "embeddedStyle",
                          StrId::STR_CAT_READER));
  add(SettingInfo::Toggle(StrId::STR_HYPHENATION, &CrossPointSettings::hyphenationEnabled, "hyphenationEnabled",
                          StrId::STR_CAT_READER));
  add(SettingInfo::Enum(StrId::STR_RULED_LINES, &CrossPointSettings::ruledLines,
                        {StrId::STR_OFF, StrId::STR_LIGHT, StrId::STR_MEDIUM, StrId::STR_DARK}, "ruledLines",
                        StrId::STR_CAT_READER));
  add(SettingInfo::Enum(StrId::STR_TEXT_DARKNESS, &CrossPointSettings::textDarkness,
                        {StrId::STR_SENSITIVITY_NORMAL, StrId::STR_DARK, StrId::STR_DARKER}, "textDarkness",
                        StrId::STR_CAT_READER));
  add(SettingInfo::Toggle(StrId::STR_TEXT_AA, &CrossPointSettings::textAntiAliasing, "textAntiAliasing",
                          StrId::STR_CAT_READER));
  add(SettingInfo::DynamicEnum(
      StrId::STR_IMAGES,
      {StrId::STR_IMAGES_DISPLAY, StrId::STR_IMAGES_DISPLAY_BW, StrId::STR_IMAGES_PLACEHOLDER,
       StrId::STR_IMAGES_SUPPRESS},
      [] { return ImageDisplayMode::selected(SETTINGS.imageRendering, SETTINGS.imageGrayscale); },
      [](const uint8_t mode) { ImageDisplayMode::apply(mode, SETTINGS.imageRendering, SETTINGS.imageGrayscale); },
      "imageRendering", StrId::STR_CAT_READER));
  add(SettingInfo::Toggle(StrId::STR_EXTRA_SPACING, &CrossPointSettings::extraParagraphSpacing, "extraParagraphSpacing",
                          StrId::STR_CAT_READER));
  add(SettingInfo::Toggle(StrId::STR_FORCE_PARAGRAPH_INDENTS, &CrossPointSettings::forceParagraphIndents,
                          "forceParagraphIndents", StrId::STR_CAT_READER));
  add(SettingInfo::Toggle(StrId::STR_FOCUS_READING, &CrossPointSettings::focusReadingEnabled, "focusReadingEnabled",
                          StrId::STR_CAT_READER));
  add(SettingInfo::Toggle(StrId::STR_GUIDE_READING, &CrossPointSettings::guideReadingEnabled, "guideReadingEnabled",
                          StrId::STR_CAT_READER));
  add(SettingInfo::Enum(StrId::STR_INDEXING_METHOD, &CrossPointSettings::indexingMethod,
                        {StrId::STR_INDEXING_INCREMENTAL, StrId::STR_INDEXING_FULL_SECTION}, "indexingMethod",
                        StrId::STR_CAT_READER));
  add(SettingInfo::Value(StrId::STR_RECAP_AFTER_TIME_AWAY, &CrossPointSettings::recapAfterDays,
                         {0, CrossPointSettings::MAX_RECAP_AFTER_DAYS, 1}, "recapAfterDays", StrId::STR_CAT_READER));

  // --- Controls ---
  add(SettingInfo::Toggle(StrId::STR_ORIENTATION_AWARE, &CrossPointSettings::sideButtonOrientationAware,
                          "sideButtonOrientationAware", StrId::STR_CAT_CONTROLS));
  add(buildSideButtonActionSetting(StrId::STR_SHORT_PWR_BTN, &CrossPointSettings::sideButtonUpShort,
                                   "sideButtonUpShort"));
  add(buildSideButtonActionSetting(StrId::STR_LONG_PRESS_ACTION, &CrossPointSettings::sideButtonUpLong,
                                   "sideButtonUpLong"));
  add(buildSideButtonActionSetting(StrId::STR_SHORT_PWR_BTN, &CrossPointSettings::sideButtonDownShort,
                                   "sideButtonDownShort"));
  add(buildSideButtonActionSetting(StrId::STR_LONG_PRESS_ACTION, &CrossPointSettings::sideButtonDownLong,
                                   "sideButtonDownLong"));
  add(SettingInfo::Enum(StrId::STR_ORIENTATION_AWARE, &CrossPointSettings::frontButtonOrientationAware,
                        {StrId::STR_NO, StrId::STR_NAV_BUTTONS, StrId::STR_ALL_BUTTONS}, "frontButtonOrientationAware",
                        StrId::STR_CAT_CONTROLS));

  add(buildShortcutSetting(StrId::STR_SHORT_PWR_BTN, &CrossPointSettings::shortPwrBtn, "shortPwrBtn",
                           ShortcutOptionCatalog::PowerButton));
  // Persist IMU preferences even when the hardware probe fails.
  add(SettingInfo::Toggle(StrId::STR_TILT_PAGE_TURN, &CrossPointSettings::tiltPageTurn, "tiltPageTurn",
                          StrId::STR_CAT_CONTROLS));
  add(SettingInfo::Enum(StrId::STR_TILT_PAGE_TURN_DIRECTION, &CrossPointSettings::tiltPageTurnDirection,
                        // X4 Classic's X-axis has the opposite sign from the original X3 calibration.
                        // Keep the stored direction, but name its physical motion accurately.
                        {StrId::STR_TILT_DIRECTION_LEFT_RIGHT_INVERTED, StrId::STR_TILT_DIRECTION_LEFT_RIGHT,
                         StrId::STR_TILT_DIRECTION_FORWARD_BACK, StrId::STR_TILT_DIRECTION_FORWARD_BACK_INVERTED},
                        "tiltPageTurnDirection", StrId::STR_CAT_CONTROLS));
  add(SettingInfo::Enum(StrId::STR_TILT_SENSITIVITY, &CrossPointSettings::tiltSensitivity,
                        {StrId::STR_SENSITIVITY_LOW, StrId::STR_SENSITIVITY_NORMAL, StrId::STR_SENSITIVITY_HIGH},
                        "tiltSensitivity", StrId::STR_CAT_CONTROLS));
  add(SettingInfo::Toggle(StrId::STR_TILT_NEXT_PAGE_ONLY, &CrossPointSettings::tiltNextPageOnly, "tiltNextPageOnly",
                          StrId::STR_CAT_CONTROLS));
  add(buildShortcutSetting(StrId::STR_LONG_PRESS_ACTION, &CrossPointSettings::longPwrBtn, "longPwrBtn",
                           ShortcutOptionCatalog::PowerButton));
  add(buildShortcutSetting(StrId::STR_POWER_BUTTON_CHORD, &CrossPointSettings::powerChordAction, "powerChordAction",
                           ShortcutOptionCatalog::ButtonChord));
  add(buildShortcutSetting(StrId::STR_SIDE_BUTTON_CHORD, &CrossPointSettings::sideButtonChordAction,
                           "sideButtonChordAction", ShortcutOptionCatalog::ButtonChord));
  add(buildSideButtonActionSetting(StrId::STR_LONG_PRESS_LEFT_ACTION, &CrossPointSettings::frontButtonLeftLong,
                                   "frontButtonLeftLong"));
  add(buildSideButtonActionSetting(StrId::STR_LONG_PRESS_RIGHT_ACTION, &CrossPointSettings::frontButtonRightLong,
                                   "frontButtonRightLong"));
  add(buildShortcutSetting(StrId::STR_LONG_PRESS_BACK_ACTION, &CrossPointSettings::longPressBackAction,
                           "longPressBackAction", ShortcutOptionCatalog::LongPress));
  add(buildShortcutSetting(StrId::STR_LONG_PRESS_MENU_ACTION, &CrossPointSettings::longPressMenuAction,
                           "longPressMenuAction", ShortcutOptionCatalog::LongPress));
  add(SettingInfo::Toggle(StrId::STR_PWR_BTN_FOOTNOTE_BACK, &CrossPointSettings::pwrBtnFootnoteBack,
                          "pwrBtnFootnoteBack", StrId::STR_CAT_CONTROLS));

  add(SettingInfo::Enum(StrId::STR_MENU_NAVIGATION, &CrossPointSettings::menuNavigation,
                        {StrId::STR_MENU_DIRECTIONAL, StrId::STR_MENU_CLASSIC}, "menuNavigation",
                        StrId::STR_CAT_CONTROLS));

  // --- System ---
  add(SettingInfo::Enum(StrId::STR_WIFI_TRANSMIT_POWER, &CrossPointSettings::wifiTransmitPower,
                        {StrId::STR_DEFAULT_VALUE, StrId::STR_WIFI_TX_POWER_15, StrId::STR_WIFI_TX_POWER_8_5,
                         StrId::STR_WIFI_TX_POWER_5, StrId::STR_WIFI_TX_POWER_2},
                        "wifiTransmitPower", StrId::STR_CAT_SYSTEM)
          .withEnumRawValues(std::vector<uint8_t>(std::begin(WifiTransmitPower::TRANSMIT_POWER_LEVELS),
                                                  std::end(WifiTransmitPower::TRANSMIT_POWER_LEVELS))));
  add(SettingInfo::String(StrId::STR_DEVICE_NAME, SETTINGS.deviceName, sizeof(SETTINGS.deviceName), "deviceName",
                          StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Value(
      StrId::STR_TIME_TO_SLEEP, &CrossPointSettings::sleepTimeoutMinutes,
      {CrossPointSettings::MIN_SLEEP_TIMEOUT_MINUTES, CrossPointSettings::MAX_SLEEP_TIMEOUT_MINUTES, 1},
      "sleepTimeoutMinutes", StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Value(StrId::STR_INSTANT_WAKE, &CrossPointSettings::instantWakeMinutes,
                         {0, InstantWakePolicy::MAX_MINUTES, InstantWakePolicy::STEP_MINUTES}, "instantWakeMinutes",
                         StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Toggle(StrId::STR_CUSTOM_BOOTSCREEN, &CrossPointSettings::customBootscreenEnabled,
                          "customBootscreenEnabled", StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Toggle(StrId::STR_SHOW_HIDDEN_FILES, &CrossPointSettings::showHiddenFiles, "showHiddenFiles",
                          StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Toggle(StrId::STR_HIDE_FILE_EXTENSION, &CrossPointSettings::hideFileExtension, "hideFileExtension",
                          StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Enum(StrId::STR_FILE_BROWSER_DISPLAY, &CrossPointSettings::fileBrowserDisplay,
                        {StrId::STR_FILE_BROWSER_DISPLAY_1_LINE, StrId::STR_FILE_BROWSER_DISPLAY_2_LINES},
                        "fileBrowserDisplay", StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Toggle(StrId::STR_REMOVE_READ_FROM_RECENTS, &CrossPointSettings::removeReadBooksFromRecents,
                          "removeReadBooksFromRecents", StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Toggle(StrId::STR_MOVE_FINISHED_TO_READ, &CrossPointSettings::moveFinishedToReadFolder,
                          "moveFinishedToReadFolder", StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Toggle(StrId::STR_AUTO_BACKUP_STATS, &CrossPointSettings::autoBackupStats, "autoBackupStats",
                          StrId::STR_CAT_SYSTEM));
  // Persisted and available to the web settings API, but category-less because
  // the on-device editor lives under System > OPDS Servers.
  add(SettingInfo::String(StrId::STR_OPDS_DEFAULT_FOLDER, SETTINGS.opdsDownloadFolder,
                          sizeof(SETTINGS.opdsDownloadFolder), "opdsDownloadFolder"));
  // Persisted here, but edited from the nearby receive screen's folder picker.
  add(SettingInfo::String(StrId::STR_NEARBY_RECEIVE_FOLDER, SETTINGS.nearbyReceiveFolder,
                          sizeof(SETTINGS.nearbyReceiveFolder), "nearbyReceiveFolder"));
  add(SettingInfo::Value(StrId::STR_IDLE_TIME_THRESHOLD, &CrossPointSettings::readingIdleTimeThresholdUnits,
                         {CrossPointSettings::MIN_READING_IDLE_TIME_THRESHOLD_UNITS,
                          CrossPointSettings::MAX_READING_IDLE_TIME_THRESHOLD_UNITS, 1},
                         "readingIdleTimeThresholdUnits", StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Toggle(StrId::STR_TRACK_READING_STATS, &CrossPointSettings::trackReadingStats, "trackReadingStats",
                          StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Toggle(StrId::STR_PERFORMANCE_MODE, &CrossPointSettings::performanceMode, "performanceMode",
                          StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Toggle(StrId::STR_WIFI_AT_HOME, &CrossPointSettings::wifiAtHome, "wifiAtHome",
                          StrId::STR_CAT_SYSTEM));

  // --- KOReader Sync (web-only, uses KOReaderCredentialStore) ---
  // Account and server only: koMatchMethod below stays in every build because
  // Nearby Position Sync reads it to choose its coordinate space.
  add(SettingInfo::DynamicEnum(
      StrId::STR_DOCUMENT_MATCHING, {StrId::STR_FILENAME, StrId::STR_BINARY},
      [] { return static_cast<uint8_t>(KOREADER_STORE.getMatchMethod()); },
      // The web settings page warns before saving a change.
      [](uint8_t v) { DocumentMatching::set(static_cast<DocumentMatchMethod>(v)); }, "koMatchMethod",
      StrId::STR_SYNC_SERVER));

  // --- BookOrbit Sync (web-only, uses BookOrbitCredentialStore) ---
  add(SettingInfo::DynamicString(
      StrId::STR_BOOKORBIT_USERNAME, [] { return BOOKORBIT_STORE.getUsername(); },
      [](const std::string& v) {
        BOOKORBIT_STORE.setCredentials(v, BOOKORBIT_STORE.getPassword());
        BOOKORBIT_STORE.saveToFile();
      },
      "boUsername", StrId::STR_BOOKORBIT_SYNC));
  add(SettingInfo::DynamicString(
      StrId::STR_BOOKORBIT_PASSWORD, [] { return BOOKORBIT_STORE.getPassword(); },
      [](const std::string& v) {
        BOOKORBIT_STORE.setCredentials(BOOKORBIT_STORE.getUsername(), v);
        BOOKORBIT_STORE.saveToFile();
      },
      "boPassword", StrId::STR_BOOKORBIT_SYNC));
  add(SettingInfo::DynamicString(
      StrId::STR_BOOKORBIT_SERVER_URL, [] { return BOOKORBIT_STORE.getServerUrl(); },
      [](const std::string& v) {
        BOOKORBIT_STORE.setServerUrl(v);
        BOOKORBIT_STORE.saveToFile();
      },
      "boServerUrl", StrId::STR_BOOKORBIT_SYNC));
  // Cloudflare Access service token: far too long for the on-screen keyboard, so these two
  // have no counterpart in BookOrbitSettingsActivity.
  add(SettingInfo::DynamicString(
      StrId::STR_BOOKORBIT_CF_CLIENT_ID, [] { return BOOKORBIT_STORE.getCfClientId(); },
      [](const std::string& v) {
        BOOKORBIT_STORE.setCfClientId(v);
        BOOKORBIT_STORE.saveToFile();
      },
      "boCfClientId", StrId::STR_BOOKORBIT_SYNC));
  add(SettingInfo::DynamicString(
      StrId::STR_BOOKORBIT_CF_CLIENT_SECRET, [] { return BOOKORBIT_STORE.getCfClientSecret(); },
      [](const std::string& v) {
        BOOKORBIT_STORE.setCfClientSecret(v);
        BOOKORBIT_STORE.saveToFile();
      },
      "boCfClientSecret", StrId::STR_BOOKORBIT_SYNC));
  add(SettingInfo::DynamicEnum(
      StrId::STR_SYNC_BEHAVIOR, {StrId::STR_ASK_EVERY_TIME, StrId::STR_SMART_SYNC},
      [] { return static_cast<uint8_t>(BOOKORBIT_STORE.getSyncBehavior()); },
      [](uint8_t v) {
        BOOKORBIT_STORE.setSyncBehavior(static_cast<BookOrbitSyncBehavior>(v));
        BOOKORBIT_STORE.saveToFile();
      },
      "boSyncBehavior", StrId::STR_BOOKORBIT_SYNC));
  add(SettingInfo::DynamicEnum(
      StrId::STR_BOOKORBIT_SYNC_ON_SLEEP, {StrId::STR_OFF, StrId::STR_ON},
      [] { return static_cast<uint8_t>(BOOKORBIT_STORE.getSyncOnSleep()); },
      [](uint8_t v) {
        BOOKORBIT_STORE.setSyncOnSleep(v != 0);
        BOOKORBIT_STORE.saveToFile();
      },
      "boSyncOnSleep", StrId::STR_BOOKORBIT_SYNC));

  // Legacy fields stay in JSON for one-time status bar migration; the web
  // editor uses /api/status-bars instead of exposing these controls.
  add(SettingInfo::Toggle(StrId::STR_CHAPTER_PAGE_COUNT, &CrossPointSettings::statusBarChapterPageCount,
                          "statusBarChapterPageCount", StrId::STR_STATUS_BARS));
  add(SettingInfo::Toggle(StrId::STR_STABLE_PAGE_NUMBERS, &CrossPointSettings::stablePageNumbers, "stablePageNumbers",
                          StrId::STR_STATUS_BARS));
  add(SettingInfo::Toggle(StrId::STR_BOOK_PROGRESS_PERCENTAGE, &CrossPointSettings::statusBarBookProgressPercentage,
                          "statusBarBookProgressPercentage", StrId::STR_STATUS_BARS));
  add(SettingInfo::Enum(StrId::STR_PERCENTAGE_FORMAT, &CrossPointSettings::statusBarBookPercentageFormat,
                        {StrId::STR_PERCENTAGE_FORMAT_WHOLE, StrId::STR_PERCENTAGE_FORMAT_ONE_DECIMAL,
                         StrId::STR_PERCENTAGE_FORMAT_TWO_DECIMALS},
                        "statusBarBookPercentageFormat", StrId::STR_STATUS_BARS));
  add(SettingInfo::Enum(StrId::STR_PROGRESS_BAR, &CrossPointSettings::statusBarProgressBar,
                        {StrId::STR_HIDE, StrId::STR_BOOK, StrId::STR_CHAPTER}, "statusBarProgressBar",
                        StrId::STR_STATUS_BARS)
          .withEnumRawValues({CrossPointSettings::HIDE_PROGRESS, CrossPointSettings::BOOK_PROGRESS,
                              CrossPointSettings::CHAPTER_PROGRESS}));
  add(SettingInfo::Enum(StrId::STR_PROGRESS_BAR_THICKNESS, &CrossPointSettings::statusBarProgressBarThickness,
                        {StrId::STR_PROGRESS_BAR_THIN, StrId::STR_PROGRESS_BAR_MEDIUM, StrId::STR_PROGRESS_BAR_THICK},
                        "statusBarProgressBarThickness", StrId::STR_STATUS_BARS));
  add(SettingInfo::Enum(StrId::STR_TITLE, &CrossPointSettings::statusBarTitle,
                        {StrId::STR_HIDE, StrId::STR_BOOK, StrId::STR_CHAPTER}, "statusBarTitle",
                        StrId::STR_STATUS_BARS)
          .withEnumRawValues(
              {CrossPointSettings::HIDE_TITLE, CrossPointSettings::BOOK_TITLE, CrossPointSettings::CHAPTER_TITLE}));
  add(SettingInfo::Enum(StrId::STR_TIME_LEFT, &CrossPointSettings::statusBarTimeLeft,
                        {StrId::STR_HIDE, StrId::STR_CHAPTER, StrId::STR_BOOK}, "statusBarTimeLeft",
                        StrId::STR_STATUS_BARS));
  add(SettingInfo::Toggle(StrId::STR_BATTERY, &CrossPointSettings::statusBarBattery, "statusBarBattery",
                          StrId::STR_STATUS_BARS));
  add(SettingInfo::Enum(StrId::STR_XTC_STATUS_BAR, &CrossPointSettings::xtcStatusBarMode,
                        {StrId::STR_HIDE, StrId::STR_BOTTOM, StrId::STR_TOP, StrId::STR_STATUS_BAR_BOTH},
                        "xtcStatusBarMode", StrId::STR_STATUS_BARS));
  add(SettingInfo::Enum(StrId::STR_STATUS_BAR_TEXT_SIZE, &CrossPointSettings::statusBarTextSize,
                        {StrId::STR_SMALL, StrId::STR_MEDIUM, StrId::STR_LARGE}, "statusBarTextSize",
                        StrId::STR_STATUS_BARS));
  add(SettingInfo::Enum(StrId::STR_STATUS_BAR_TEXT_SIZE, &CrossPointSettings::displayStatusBarTextSize,
                        {StrId::STR_SMALL, StrId::STR_MEDIUM, StrId::STR_LARGE}, "displayStatusBarTextSize",
                        StrId::STR_CAT_DISPLAY));
  // Clock detail entries live under System > Device in the device UI.
  // Range 0..104 = quarter-hour steps from UTC-12:00 to UTC+14:00, biased by 48.
  add(SettingInfo::Value(StrId::STR_CLOCK_UTC_OFFSET, &CrossPointSettings::clockUtcOffsetQ, {0, 104, 1},
                         "clockUtcOffsetQ", StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Enum(StrId::STR_CLOCK_FORMAT, &CrossPointSettings::clockFormat,
                        {StrId::STR_CLOCK_FORMAT_24H, StrId::STR_CLOCK_FORMAT_12H}, "clockFormat",
                        StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Enum(StrId::STR_DATE_FORMAT, &CrossPointSettings::dateFormat,
                        {StrId::STR_DATE_FORMAT_MONTH_DAY_YEAR_LONG, StrId::STR_DATE_FORMAT_DAY_MONTH_YEAR_LONG,
                         StrId::STR_DATE_FORMAT_MONTH_DAY_YEAR_NUMERIC, StrId::STR_DATE_FORMAT_DAY_MONTH_YEAR_NUMERIC,
                         StrId::STR_DATE_FORMAT_YEAR_MONTH_DAY_NUMERIC, StrId::STR_DATE_FORMAT_MONTH_DAY_NUMERIC,
                         StrId::STR_DATE_FORMAT_DAY_MONTH_NUMERIC, StrId::STR_DATE_FORMAT_MONTH_DAY_LONG,
                         StrId::STR_DATE_FORMAT_DAY_MONTH_LONG},
                        "dateFormat", StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Enum(
      StrId::STR_DATE_SEPARATOR, &CrossPointSettings::dateSeparator,
      {StrId::STR_DATE_SEPARATOR_PERIOD, StrId::STR_DATE_SEPARATOR_HYPHEN, StrId::STR_DATE_SEPARATOR_SLASH},
      "dateSeparator", StrId::STR_CAT_SYSTEM));
  add(SettingInfo::Toggle(StrId::STR_KEEP_CLOCK_IN_SLEEP, &CrossPointSettings::keepClockInSleep, "keepClockInSleep",
                          StrId::STR_CAT_SYSTEM));
  // Persistence flag for NTP debounce. Resetting from the web UI forces a re-sync
  // on next WiFi connect, which is useful when crossing time zones.
  add(SettingInfo::Toggle(StrId::STR_CLOCK_SYNCED, &CrossPointSettings::clockHasBeenSynced, "clockHasBeenSynced",
                          StrId::STR_CAT_SYSTEM));
}

std::vector<SettingInfo> getBaseSettingsList() {
  std::vector<SettingInfo> settings;
  settings.reserve(BASE_SETTINGS_CAPACITY);
  forEachBaseSetting([&settings](SettingInfo&& setting) { settings.push_back(std::move(setting)); });
  return settings;
}
