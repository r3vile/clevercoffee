/**
 * @file displayTemplateMinimal.h
 *
 * @brief Minimal display template with centered temperature and progress bar
 */

#pragma once

// =============================================================================
// LAYOUT CONFIGURATION
// =============================================================================

namespace MinimalLayout {
    // Screen dimensions
    constexpr int DISPLAY_WIDTH = 128;
    constexpr int DISPLAY_HEIGHT = 64;

    // Progress bar configuration
    constexpr int PROGRESS_BAR_X = 5;
    constexpr int PROGRESS_BAR_Y = 58;
    constexpr int PROGRESS_BAR_WIDTH = 120;
    constexpr int PROGRESS_BAR_HEIGHT = 5;
    constexpr int PROGRESS_BAR_RADIUS = 2;

    // Content area (above progress bar)
    constexpr int CONTENT_HEIGHT = DISPLAY_HEIGHT - PROGRESS_BAR_HEIGHT;
    constexpr int CONTENT_CENTER_Y = CONTENT_HEIGHT / 2;
    constexpr int CONTENT_CENTER_X = DISPLAY_WIDTH / 2;

    // Icon configuration
    constexpr int ICON_X = PROGRESS_BAR_X;
    constexpr int ICON_SIZE = 40;
    constexpr int ICON_Y = CONTENT_CENTER_Y - (ICON_SIZE / 2);  // Vertically centered

    // Text area (right of icon)
    constexpr int TEXT_AREA_START = ICON_X + ICON_SIZE + 3;
    constexpr int TEXT_AREA_WIDTH = DISPLAY_WIDTH - TEXT_AREA_START;
    constexpr int TEXT_CENTER_X = (TEXT_AREA_START + DISPLAY_WIDTH) / 2;
    constexpr int TEXT_CENTER_Y = CONTENT_CENTER_Y;

    // Temperature display (when no logo)
    constexpr int TEMP_CENTER_X = DISPLAY_WIDTH / 2;  // 64px
    constexpr int TEMP_CENTER_Y = CONTENT_HEIGHT / 2;  // 29px

    // Brew display text positions (two lines centered in content area)
    constexpr int BREW_TIME_Y = 10;
    constexpr int BREW_WEIGHT_Y = 30;

    // Degree symbol
    constexpr int DEGREE_SYMBOL_OFFSET = 4;
    constexpr int DEGREE_SYMBOL_RADIUS = 3;

    // Heating threshold
    constexpr float HEATING_THRESHOLD = 5.0f;
}

// =============================================================================
// HELPER FUNCTIONS
// =============================================================================

/**
 * @brief Draw a rounded progress bar
 * @param x X position
 * @param y Y position
 * @param width Total width
 * @param height Bar height
 * @param progress Progress value (0.0 to 1.0)
 * @param radius Corner radius
 */
inline void drawProgressBar(int x, int y, int width, int height, float progress, int radius) {
    // Clamp progress to valid range
    if (progress < 0) progress = 0;
    if (progress > 1) progress = 1;

    // Draw outline
    u8g2->drawRFrame(x, y, width, height, radius);

    // Draw filled portion
    int filledWidth = static_cast<int>(width * progress);
    if (filledWidth > radius * 2) {
        u8g2->drawRBox(x, y, filledWidth, height, radius);
    } else if (filledWidth > 0) {
        u8g2->drawBox(x, y, filledWidth, height);
    }
}

/**
 * @brief Draw text centered horizontally at a given position
 * @param text Text to draw
 * @param centerX X center position
 * @param baselineY Y baseline position
 */
inline void drawCenteredText(const char* text, int centerX, int baselineY) {
    int textWidth = u8g2->getStrWidth(text);
    int textX = centerX - (textWidth / 2);
    u8g2->setCursor(textX, baselineY);
    u8g2->print(text);
}

/**
 * @brief Draw a 40x40 icon at the standard position
 * @param icon Pointer to bitmap data
 * @param animationProgress Animation progress (0.0 to 1.0). If < 1.0, progressively reveals icon from bottom to top
 */
inline void drawIcon(const unsigned char* icon, float animationProgress = 1.0f) {
    using namespace MinimalLayout;

    // If animation is active, use clipping to progressively reveal the icon
    if (animationProgress < 1.0f) {
        // Clamp animation progress to valid range
        if (animationProgress < 0) animationProgress = 0;
        if (animationProgress > 1.0f) animationProgress = 1.0f;

        // Calculate the clip window: reveal from bottom to top
        // clipTop is the top edge of the visible portion
        int clipTop = ICON_Y + ICON_SIZE - static_cast<int>(ICON_SIZE * animationProgress);

        // Set clipping window to show only the bottom portion of the icon
        u8g2->setClipWindow(ICON_X, clipTop, ICON_X + ICON_SIZE, ICON_Y + ICON_SIZE);

        // Draw the icon (only clipped portion will be visible)
        u8g2->drawXBMP(ICON_X, ICON_Y, ICON_SIZE, ICON_SIZE, icon);

        // Reset clipping to full screen
        u8g2->setMaxClipWindow();
    } else {
        // Draw icon normally without clipping
        u8g2->drawXBMP(ICON_X, ICON_Y, ICON_SIZE, ICON_SIZE, icon);
    }
}

/**
 * @brief Calculate progress ratio with bounds checking
 * @param current Current value
 * @param target Target value
 * @return Progress ratio (0.0 to 1.0)
 */
inline float calculateProgress(float current, float target) {
    if (target <= 0) return 0;
    float progress = current / target;
    if (progress < 0) return 0;
    if (progress > 1) return 1;
    return progress;
}

// =============================================================================
// BREW/FLUSH/HOT WATER DISPLAY
// =============================================================================

inline void drawBrewDisplay(bool isManualFlush, bool isHotWater, bool isBrewing) {
    using namespace MinimalLayout;

    // Draw appropriate icon
    if (isManualFlush) {
        drawIcon(Manual_Flush_Logo);
    } else if (isHotWater) {
        drawIcon(Hot_Water_Logo);
    } else {
        drawIcon(Brew_Cup_Logo);
    }

    // Set font for time and weight
    u8g2->setFont(u8g2_font_profont22_tr);

    // Draw time
    char timeStr[16];
    int timeMs = isHotWater ? currPumpOnTime : currBrewTime;
    snprintf(timeStr, sizeof(timeStr), "%ds", timeMs / 1000);
    drawCenteredText(timeStr, TEXT_CENTER_X, BREW_TIME_Y);

    // Draw weight if scale is enabled (but not on hot water)
    if (scale && config.get<bool>("hardware.sensors.scale.enabled") && !isHotWater) {
        char weightStr[16];
        snprintf(weightStr, sizeof(weightStr), "%dg", static_cast<int>(currBrewWeight));
        drawCenteredText(weightStr, TEXT_CENTER_X, BREW_WEIGHT_Y);
    }

    // Progress bar: use time-based if brew by time is enabled, otherwise use weight-based
    if (!isHotWater) {
        float progress = 0.0f;
        bool showProgressBar = false;

        // Check if brew by time is enabled
        bool brewByTimeEnabled = config.get<bool>("brew.by_time.enabled") && config.get<int>("brew.mode") == 1;
        bool brewByWeightEnabled = config.get<bool>("brew.by_weight.enabled") && config.get<int>("brew.mode") == 1;
        bool scaleEnabled = scale && config.get<bool>("hardware.sensors.scale.enabled");

        if (brewByTimeEnabled) {
            progress = calculateProgress(currBrewTime, totalTargetBrewTime);
            showProgressBar = (progress < 1.0f || isBrewing);
        } else if (brewByWeightEnabled && scaleEnabled) {
            progress = calculateProgress(currBrewWeight, ParameterRegistry::getInstance().getParameterById("brew.by_weight.target_weight")->getValueAs<float>());
            showProgressBar = (progress < 1.0f || isBrewing);
        }

        // Draw progress bar if we have valid progress
        if (showProgressBar) {
            drawProgressBar(PROGRESS_BAR_X, PROGRESS_BAR_Y, PROGRESS_BAR_WIDTH,
                            PROGRESS_BAR_HEIGHT, progress, PROGRESS_BAR_RADIUS);
        }
    }
}

// =============================================================================
// NORMAL TEMPERATURE DISPLAY
// =============================================================================

inline void drawTemperatureDisplay() {
    using namespace MinimalLayout;

    // Determine display state
    bool isHeating = (setpoint - temperature > HEATING_THRESHOLD);
    bool isPidMode = (machineState == kPidNormal || machineState == kSteam);
    bool showLogo = config.get<bool>("display.heating_logo") && isPidMode;

    // Draw logo if enabled
    if (showLogo) {
        if (isHeating) {
            // Calculate animation progress from isrCounter (0-999ms cycle)
            // Map to 0.0-1.0 for smooth progressive reveal
            float animationProgress = isrCounter / 1000.0f;
            drawIcon(Heating_Logo, animationProgress);
        } else if (machineState == kSteam) {
            drawIcon(Steam_Logo);
        } else {
            drawIcon(Brew_Cup_Logo);
        }
    }

    // Set font and prepare temperature string
    u8g2->setFont(u8g2_font_fub25_tn);
    char tempStr[8];
    snprintf(tempStr, sizeof(tempStr), "%d", static_cast<int>(temperature));

    int textWidth = u8g2->getStrWidth(tempStr);
    int fontAscent = u8g2->getAscent();

    // Calculate text position
    int textX = TEXT_CENTER_X - (textWidth + DEGREE_SYMBOL_OFFSET + DEGREE_SYMBOL_RADIUS * 2) / 2;

    int textY = TEMP_CENTER_Y - (fontAscent / 2);

    // Check blinking state
    bool nearSetpoint = fabs(temperature - setpoint) <= config.get<float>("display.blinking.delta");
    int blinkMode = config.get<int>("display.blinking.mode");
    bool shouldBlink = (nearSetpoint && blinkMode == 1) || (!nearSetpoint && blinkMode == 2);
    bool isBlinkOff = isrCounter < 500 && shouldBlink;

    // Draw temperature and degree symbol (unless blinking off)
    if (!isBlinkOff) {
        u8g2->setCursor(textX, textY);
        u8g2->print(tempStr);

        // Degree symbol positioned at top of digits
        int degreeX = u8g2->getCursorX() + DEGREE_SYMBOL_OFFSET;
        u8g2->drawCircle(degreeX, textY, DEGREE_SYMBOL_RADIUS);
    }

    // Progress bar showing temperature progress (hide when progress is 100%)
    float progress = calculateProgress(temperature, setpoint);
    if (progress < 1.0f) {
        drawProgressBar(PROGRESS_BAR_X, PROGRESS_BAR_Y, PROGRESS_BAR_WIDTH,
                        PROGRESS_BAR_HEIGHT, progress, PROGRESS_BAR_RADIUS);
    }
}

// =============================================================================
// MAIN DISPLAY FUNCTION
// =============================================================================

/**
 * @brief Send data to display - main entry point
 */
inline void printScreen() {
    u8g2->clearBuffer();

    // Determine current display mode
    bool isBrewing = shouldDisplayBrewTimer();
    bool isManualFlush = (machineState == kManualFlush);
    bool isHotWater = (machineState == kHotWater);
    bool showBrewDisplay = isBrewing || isManualFlush || isHotWater;

    if (showBrewDisplay) {
        drawBrewDisplay(isManualFlush, isHotWater, isBrewing);
    } else {
        drawTemperatureDisplay();
    }

    displayBufferReady = true;
}
