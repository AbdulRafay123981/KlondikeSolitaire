#include "../gui/BoardLayout.h"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <random>
#include <vector>

using namespace BoardLayout;

#define REQUIRE(condition, message)                                            \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::cout << "FAIL: " << message << "\n";                                \
      return false;                                                            \
    }                                                                          \
  } while (0)

namespace {

const double Epsilon = 1e-9;

Metrics metricsForWindow(int windowWidth, int windowHeight) {
  const Size content = contentSizeForWindow(windowWidth, windowHeight);

  return computeMetrics(content.width, content.height);
}

// A spread of window sizes from the floor up to a very large display,
// including very wide and very tall shapes.
std::vector<Size> sampleWindows() {
  std::vector<Size> windows;

  const Size floorSize = floorWindowSize();

  for (int width = floorSize.width; width <= 4000; width += 37) {
    windows.push_back(windowSizeForWidth(width));
  }

  windows.push_back(floorSize);
  windows.push_back(comfortableWindowSize());

  std::mt19937 random(12345);

  for (int i = 0; i < 400; ++i) {
    const int width =
        floorSize.width + static_cast<int>(random() % (5000 - floorSize.width));
    const int height = floorSize.height +
                       static_cast<int>(random() % (3000 - floorSize.height));

    windows.push_back(Size{width, height});
  }

  // Extremes: ultrawide, tall and narrow, and exactly the floor on one axis.
  windows.push_back(Size{5000, floorSize.height});
  windows.push_back(Size{floorSize.width, 3000});
  windows.push_back(Size{3440, 1440});
  windows.push_back(Size{1080, 1920});

  return windows;
}

// ---------------------------------------------------------------------------

bool testLayoutGeometry() {
  for (const Size &window : sampleWindows()) {
    const Metrics m = metricsForWindow(window.width, window.height);

    REQUIRE(m.fits, "layout does not fit a " << window.width << "x"
                                             << window.height << " window");

    REQUIRE(m.cardWidth >= MinCardWidth, "card too narrow");
    REQUIRE(std::fabs(m.cardHeight - CardAspect * m.cardWidth) <= 0.5 + Epsilon,
            "card aspect ratio drifted at " << window.width << "x"
                                            << window.height);

    // Seven columns, evenly spaced and centred.
    REQUIRE(m.columnPitch == m.cardWidth + m.columnGap, "column pitch");
    REQUIRE(m.boardLeft >= 0, "board starts left of the content area");
    REQUIRE(m.boardLeft + m.boardWidth <= m.contentWidth,
            "board extends past the content area");

    const int leftMargin = m.boardLeft;
    const int rightMargin = m.contentWidth - (m.boardLeft + m.boardWidth);
    REQUIRE(std::abs(leftMargin - rightMargin) <= 1,
            "board is not centred at " << window.width << "x" << window.height);

    for (int column = 1; column < ColumnCount; ++column) {
      REQUIRE(columnX(m, column) - columnX(m, column - 1) == m.columnPitch,
              "columns are not evenly spaced");
    }

    REQUIRE(columnX(m, ColumnCount - 1) + m.cardWidth ==
                m.boardLeft + m.boardWidth,
            "last column does not end at the board edge");

    // Rows stack from the top without overlapping and stay inside the area.
    REQUIRE(m.controlsY >= 0, "controls above the content area");
    REQUIRE(m.controlsY + m.controlsHeight <= m.pilesY, "controls overlap piles");
    REQUIRE(m.pilesY + m.cardHeight <= m.tableauY, "piles overlap tableau");
    REQUIRE(m.tableauY + m.tableauHeight <= m.statusY,
            "tableau overlaps status at " << window.width << "x"
                                          << window.height);
    REQUIRE(m.statusY + m.statusHeight <= m.contentHeight,
            "status below the content area");

    // The longest possible column always fits in the tableau area.
    const int worstCase = static_cast<int>(
        std::ceil((MaxFaceDown * FaceDownHard + (MaxFaceUp - 1) * FaceUpHard) *
                  m.cardHeight));
    REQUIRE(m.tableauHeight >= m.cardHeight + worstCase,
            "tableau too short for a 19-card column at " << window.width << "x"
                                                         << window.height);

    // Readability floors.
    REQUIRE(m.controlFontPx >= MinFontPx, "control font below the floor");
    REQUIRE(m.statusFontPx >= MinFontPx, "status font below the floor");
    REQUIRE(m.rankFontPx >= 9 && m.backFontPx >= 10 && m.stockFontPx >= 9 &&
                m.glyphFontPx >= 10 && m.labelFontPx >= 8,
            "card text below the floor");
    REQUIRE(m.borderPx >= 1 && m.radiusPx >= 3, "border or radius below floor");
    REQUIRE(m.controlsHeight >= 2 * m.controlFontPx, "controls row too short");
  }

  std::cout << "PASS: Layout geometry is valid for every sampled window size.\n";
  return true;
}

bool testCardSizeNeverShrinksAsWindowGrows() {
  int previous = 0;

  for (int width = floorWindowSize().width; width <= 3000; ++width) {
    const Size window = windowSizeForWidth(width);
    const Metrics m = metricsForWindow(window.width, window.height);

    REQUIRE(m.cardWidth >= previous,
            "card shrank from " << previous << " to " << m.cardWidth
                                << " when the window grew to " << width);
    previous = m.cardWidth;
  }

  previous = 0;
  for (int height = 300; height <= 1000; ++height) {
    const Metrics m = computeMetrics(700, height);
    REQUIRE(m.cardWidth >= previous, "card shrank as content height grew");
    previous = m.cardWidth;
  }

  previous = 0;
  for (int width = 300; width <= 1400; ++width) {
    const Metrics m = computeMetrics(width, 600);
    REQUIRE(m.cardWidth >= previous, "card shrank as content width grew");
    previous = m.cardWidth;
  }

  std::cout << "PASS: Card size never shrinks as the window or content grows.\n";
  return true;
}

bool testLayoutIsDeterministic() {
  const Metrics a = computeMetrics(612, 405);
  const Metrics b = computeMetrics(612, 405);

  REQUIRE(a.cardWidth == b.cardWidth && a.cardHeight == b.cardHeight &&
              a.boardLeft == b.boardLeft && a.tableauY == b.tableauY &&
              a.tableauHeight == b.tableauHeight && a.statusY == b.statusY,
          "same input gave different layouts");

  const Size comfortable = comfortableWindowSize();
  const Size content =
      contentSizeForWindow(comfortable.width, comfortable.height);
  const Metrics nominal = nominalMetrics();
  const Metrics direct = computeMetrics(content.width, content.height);

  REQUIRE(nominal.cardWidth == direct.cardWidth &&
              nominal.tableauHeight == direct.tableauHeight,
          "nominal metrics do not match the comfortable window");

  std::cout << "PASS: Layout is deterministic.\n";
  return true;
}

// ---------------------------------------------------------------------------

bool testEveryLegalColumnFits() {
  for (const Size &window : sampleWindows()) {
    const Metrics m = metricsForWindow(window.width, window.height);

    for (int faceDown = 0; faceDown <= MaxFaceDown; ++faceDown) {
      for (int faceUp = 1; faceUp <= MaxFaceUp; ++faceUp) {
        const Offsets o = columnOffsets(m, faceDown, faceUp);
        const int count = faceDown + faceUp;

        // Offsets stay between the hard floor and the preferred overlap.
        REQUIRE(o.faceDown >= FaceDownHard * m.cardHeight - Epsilon,
                "face-down strip below the hard floor");
        REQUIRE(o.faceDown <= FaceDownPreferred * m.cardHeight + Epsilon,
                "face-down strip above preferred");
        REQUIRE(o.faceUp >= FaceUpHard * m.cardHeight - Epsilon,
                "face-up strip below the hard floor at "
                    << window.width << "x" << window.height << " (down "
                    << faceDown << ", up " << faceUp << ")");
        REQUIRE(o.faceUp <= FaceUpPreferred * m.cardHeight + Epsilon,
                "face-up strip above preferred");

        // The column fits, and card tops strictly increase.
        int previousTop = -1;
        for (int index = 0; index < count; ++index) {
          const int top = cardTop(o, faceDown, index);
          REQUIRE(top > previousTop, "card tops do not increase at "
                                         << window.width << "x" << window.height
                                         << " (down " << faceDown << ", up "
                                         << faceUp << ")");
          previousTop = top;
        }

        REQUIRE(cardTop(o, faceDown, 0) == 0, "first card not at the top");
        REQUIRE(cardTop(o, faceDown, count - 1) + m.cardHeight <=
                    m.tableauHeight,
                "column of " << count << " cards (down " << faceDown << ", up "
                             << faceUp << ") overflows at " << window.width
                             << "x" << window.height);

        // If the soft floors fit, they are honoured.
        const double room = m.tableauHeight - m.cardHeight;
        const double softNeed = faceDown * FaceDownSoft * m.cardHeight +
                                (faceUp - 1) * FaceUpSoft * m.cardHeight;
        if (softNeed <= room + Epsilon) {
          REQUIRE(o.faceDown >= FaceDownSoft * m.cardHeight - Epsilon,
                  "face-down strip below the soft floor though it fits");
          REQUIRE(faceUp == 1 ||
                      o.faceUp >= FaceUpSoft * m.cardHeight - Epsilon,
                  "face-up strip below the soft floor though it fits");
        }
      }
    }
  }

  std::cout << "PASS: Every legal column (up to 6 down + 13 up) fits at every "
               "sampled size.\n";
  return true;
}

bool testOffsetsNeverGrowAsColumnsGrow() {
  for (const Size &window : sampleWindows()) {
    const Metrics m = metricsForWindow(window.width, window.height);

    for (int faceDown = 0; faceDown <= MaxFaceDown; ++faceDown) {
      for (int faceUp = 1; faceUp < MaxFaceUp; ++faceUp) {
        const Offsets shorter = columnOffsets(m, faceDown, faceUp);
        const Offsets longer = columnOffsets(m, faceDown, faceUp + 1);

        REQUIRE(longer.faceUp <= shorter.faceUp + Epsilon &&
                    longer.faceDown <= shorter.faceDown + Epsilon,
                "overlap grew when a face-up card was added");
      }
    }

    for (int faceUp = 1; faceUp <= MaxFaceUp; ++faceUp) {
      for (int faceDown = 0; faceDown < MaxFaceDown; ++faceDown) {
        const Offsets shorter = columnOffsets(m, faceDown, faceUp);
        const Offsets longer = columnOffsets(m, faceDown + 1, faceUp);

        REQUIRE(longer.faceUp <= shorter.faceUp + Epsilon &&
                    longer.faceDown <= shorter.faceDown + Epsilon,
                "overlap grew when a face-down card was added");
      }
    }
  }

  std::cout << "PASS: Overlap only ever shrinks as a column gets longer.\n";
  return true;
}

bool testShortColumnsKeepPreferredOverlap() {
  const Size big = windowSizeForWidth(1904);
  const Metrics m = metricsForWindow(big.width, big.height);

  const Offsets two = columnOffsets(m, 1, 1);
  REQUIRE(std::fabs(two.faceDown - FaceDownPreferred * m.cardHeight) < Epsilon &&
              std::fabs(two.faceUp - FaceUpPreferred * m.cardHeight) < Epsilon,
          "a short column should use the preferred overlap on a large window");

  const Offsets four = columnOffsets(m, 2, 2);
  REQUIRE(std::fabs(four.faceUp - FaceUpPreferred * m.cardHeight) < Epsilon,
          "a 4-card column should use the preferred overlap on a large window");

  // The initial deal: columns have 0..6 face-down cards and one face-up card.
  for (int faceDown = 0; faceDown <= MaxFaceDown; ++faceDown) {
    const Offsets o = columnOffsets(m, faceDown, 1);
    REQUIRE(std::fabs(o.faceDown - FaceDownPreferred * m.cardHeight) < Epsilon,
            "the opening deal should not need compressed overlap");
  }

  std::cout << "PASS: Short columns keep the preferred overlap.\n";
  return true;
}

// ---------------------------------------------------------------------------

bool testMinimumSizeCriteria() {
  const Size comfortable = comfortableWindowSize();
  const Size floorSize = floorWindowSize();

  REQUIRE(softStripForWindowWidth(comfortable.width) >= ComfortableSoftStripPx,
          "comfortable window misses the 14 px strip criterion");
  REQUIRE(softStripForWindowWidth(comfortable.width - 1) <
              ComfortableSoftStripPx,
          "comfortable window is not the smallest that meets the criterion");

  REQUIRE(softStripForWindowWidth(floorSize.width) >= FloorSoftStripPx,
          "floor window misses the 10 px strip criterion");
  REQUIRE(softStripForWindowWidth(floorSize.width - 1) < FloorSoftStripPx,
          "floor window is not the smallest that meets the criterion");

  REQUIRE(floorSize.width < comfortable.width &&
              floorSize.height < comfortable.height,
          "floor window should be smaller than the comfortable window");

  REQUIRE(comfortable.height ==
              windowSizeForWidth(comfortable.width).height &&
              floorSize.height == windowSizeForWidth(floorSize.width).height,
          "minimum windows must keep the artwork's aspect ratio");

  // The floor window is itself a valid, fitting layout.
  REQUIRE(metricsForWindow(floorSize.width, floorSize.height).fits,
          "the floor window must fit the layout");

  std::cout << "PASS: Minimum-size criteria are met and tight (comfortable "
            << comfortable.width << "x" << comfortable.height << ", floor "
            << floorSize.width << "x" << floorSize.height << ").\n";
  return true;
}

bool testScreenAwareMinimum() {
  const Size comfortable = comfortableWindowSize();
  const Size floorSize = floorWindowSize();

  // Plenty of room: the comfortable size is enforced.
  for (int width = comfortable.width; width <= 4000; width += 61) {
    for (int height = comfortable.height; height <= 2400; height += 53) {
      const Size minimum = minimumWindowSize(width, height);
      REQUIRE(minimum.width == comfortable.width &&
                  minimum.height == comfortable.height,
              "large screen " << width << "x" << height
                              << " should enforce the comfortable size");
    }
  }

  // Smaller screens: the window can always be shown in full, down to the floor.
  for (int width = 300; width < 4000; width += 17) {
    for (int height = 200; height < 2400; height += 13) {
      const Size minimum = minimumWindowSize(width, height);

      REQUIRE(minimum.width >= floorSize.width &&
                  minimum.height >= floorSize.height,
              "minimum below the floor for client " << width << "x" << height);
      REQUIRE(minimum.width <= comfortable.width &&
                  minimum.height <= comfortable.height,
              "minimum above the comfortable size for client "
                  << width << "x" << height);
      REQUIRE(minimum.height == windowSizeForWidth(minimum.width).height,
              "minimum lost the artwork aspect ratio");

      const bool floorFits =
          width >= floorSize.width && height >= floorSize.height;
      if (floorFits) {
        REQUIRE(minimum.width <= width && minimum.height <= height,
                "minimum " << minimum.width << "x" << minimum.height
                           << " does not fit a " << width << "x" << height
                           << " client even though the floor does");
      } else {
        REQUIRE(minimum.width == floorSize.width &&
                    minimum.height == floorSize.height,
                "client smaller than the floor must get the floor window");
      }
    }
  }

  // A bigger screen never gets a smaller minimum.
  for (int height : {400, 520, 641, 780, 1000}) {
    int previous = 0;
    for (int width = 300; width <= 3000; ++width) {
      const Size minimum = minimumWindowSize(width, height);
      REQUIRE(minimum.width >= previous,
              "minimum shrank as the client got wider (height " << height
                                                                << ")");
      previous = minimum.width;
    }
  }

  for (int width : {600, 900, 1100, 1264, 1900}) {
    int previous = 0;
    for (int height = 200; height <= 2400; ++height) {
      const Size minimum = minimumWindowSize(width, height);
      REQUIRE(minimum.height >= previous,
              "minimum shrank as the client got taller (width " << width
                                                                << ")");
      previous = minimum.height;
    }
  }

  std::cout << "PASS: The minimum size adapts to the screen between the floor "
               "and the comfortable size.\n";
  return true;
}

bool testCommonScreens() {
  struct Screen {
    int width;
    int height;
    int scalePercent;
  };

  // Physical resolution and Windows display scale of common displays.
  const Screen screens[] = {
      {1024, 768, 100},  {1280, 720, 100},  {1366, 768, 100},
      {1366, 768, 125},  {1366, 768, 150},  {1440, 900, 100},
      {1440, 900, 125},  {1536, 864, 100},  {1536, 864, 125},
      {1600, 900, 100},  {1600, 900, 125},  {1920, 1080, 100},
      {1920, 1080, 125}, {1920, 1080, 150}, {1920, 1080, 175},
      {1920, 1080, 200}, {1920, 1200, 100}, {1920, 1200, 150},
      {2256, 1504, 150}, {2256, 1504, 200}, {2560, 1080, 100},
      {2560, 1440, 100}, {2560, 1440, 150}, {2560, 1600, 150},
      {2560, 1600, 200}, {3440, 1440, 100}, {3840, 2160, 150},
      {3840, 2160, 200}, {3840, 2160, 250}, {1080, 1920, 100}};

  // Conservative frame allowance (Windows 11 taskbar, title bar, borders).
  const int taskbar = 48;
  const int titleBar = 39;
  const int frameWidth = 16;

  const Size floorSize = floorWindowSize();
  const Size comfortable = comfortableWindowSize();

  int comfortableCount = 0;
  int reducedCount = 0;
  int belowFloorCount = 0;

  for (const Screen &screen : screens) {
    const int logicalWidth = screen.width * 100 / screen.scalePercent;
    const int logicalHeight = screen.height * 100 / screen.scalePercent;
    const int clientWidth = logicalWidth - frameWidth;
    const int clientHeight = logicalHeight - taskbar - titleBar;

    const Size minimum = minimumWindowSize(clientWidth, clientHeight);
    const Size initial = defaultWindowSize(logicalWidth, logicalHeight - taskbar,
                                           minimum);

    REQUIRE(initial.width >= minimum.width && initial.height >= minimum.height,
            "default window below the minimum");

    if (clientWidth < floorSize.width || clientHeight < floorSize.height) {
      // Below the supported floor: documented limitation.
      REQUIRE(minimum.width == floorSize.width, "below-floor screen");
      ++belowFloorCount;
      continue;
    }

    REQUIRE(minimum.width <= clientWidth && minimum.height <= clientHeight,
            "minimum does not fit a " << screen.width << "x" << screen.height
                                      << " screen at " << screen.scalePercent
                                      << "%");

    if (minimum.width == comfortable.width) {
      ++comfortableCount;
    } else {
      ++reducedCount;
    }
  }

  std::cout << "PASS: " << comfortableCount
            << " common screens enforce the comfortable minimum, "
            << reducedCount << " get a reduced minimum that still fits, "
            << belowFloorCount << " are below the supported floor.\n";
  return true;
}

bool testDefaultWindowSize() {
  const Size comfortable = comfortableWindowSize();

  // A huge screen is capped.
  Size size = defaultWindowSize(3840, 2100, comfortable);
  REQUIRE(size.width == DefaultMaxWindowWidth,
          "default width should be capped on a huge screen");
  REQUIRE(size.height == windowSizeForWidth(size.width).height,
          "default window must keep the artwork aspect ratio");

  // A mid-sized screen uses most of the available area but not all of it.
  size = defaultWindowSize(1920, 1040, comfortable);
  REQUIRE(size.width <= DefaultScreenFraction * 1920 + 1 &&
              size.height <= DefaultScreenFraction * 1040 + 1,
          "default window exceeds the screen fraction");
  REQUIRE(size.width >= comfortable.width, "default window below the minimum");

  // A small screen falls back to the minimum.
  size = defaultWindowSize(900, 500, floorWindowSize());
  REQUIRE(size.width == floorWindowSize().width &&
              size.height == floorWindowSize().height,
          "a tiny screen should get the minimum window");

  // Never below the minimum, never above the cap unless the minimum is bigger.
  for (int width = 300; width <= 4500; width += 41) {
    for (int height = 200; height <= 2600; height += 37) {
      const Size minimum = minimumWindowSize(width, height);
      const Size initial = defaultWindowSize(width, height, minimum);

      REQUIRE(initial.width >= minimum.width && initial.height >= minimum.height,
              "default smaller than minimum");
      REQUIRE(initial.width <= std::max(minimum.width, DefaultMaxWindowWidth),
              "default exceeds the width cap");
    }
  }

  std::cout << "PASS: Default window size keeps the aspect ratio, respects the "
               "cap and never falls below the minimum.\n";
  return true;
}

bool testContentAreaMatchesArtworkGeometry() {
  for (const Size &window : sampleWindows()) {
    const Size content = contentSizeForWindow(window.width, window.height);

    const TerminalGeometry::Fit fit =
        TerminalGeometry::fitArt(window.width, window.height);

    // Within a pixel of the exact (unrounded) content rectangle.
    REQUIRE(std::fabs(content.width - TerminalGeometry::ContentRect.w * fit.scale) <=
                1.0 + Epsilon,
            "content width differs from the exact scaled width");
    REQUIRE(std::fabs(content.height -
                      TerminalGeometry::ContentRect.h * fit.scale) <=
                1.0 + Epsilon,
            "content height differs from the exact scaled height");

    // Its shape never changes, whatever the window shape.
    const double aspect = static_cast<double>(content.width) / content.height;
    const double expected =
        TerminalGeometry::ContentRect.w / TerminalGeometry::ContentRect.h;
    REQUIRE(std::fabs(aspect - expected) < 0.02,
            "content area aspect ratio changed with the window shape");
  }

  std::cout << "PASS: The content area keeps its shape for every window shape.\n";
  return true;
}

} // namespace

int main() {
  if (!testLayoutGeometry() || !testCardSizeNeverShrinksAsWindowGrows() ||
      !testLayoutIsDeterministic() || !testEveryLegalColumnFits() ||
      !testOffsetsNeverGrowAsColumnsGrow() ||
      !testShortColumnsKeepPreferredOverlap() || !testMinimumSizeCriteria() ||
      !testScreenAwareMinimum() || !testCommonScreens() ||
      !testDefaultWindowSize() || !testContentAreaMatchesArtworkGeometry()) {
    return 1;
  }

  std::cout << "All board layout tests passed!\n";

  return 0;
}
