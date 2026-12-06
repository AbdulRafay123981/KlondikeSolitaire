#ifndef BOARDLAYOUT_H
#define BOARDLAYOUT_H

// Responsive layout of the Klondike board inside the CRT content area.
//
// Everything is derived at runtime from the size of the content area, so the
// board scales with the window and with Windows display scaling (all lengths
// are logical pixels). The numbers below are dimensionless proportions plus a
// few absolute readability floors (minimum font size, minimum gaps); there are
// no screen sizes or machine-specific values.
//
// This header has no Qt dependency, so the maths can be tested with a plain
// C++ compiler (tests/board_layout_test.cpp).

#include "TerminalGeometry.h"

#include <algorithm>
#include <cmath>

namespace BoardLayout {

// ---------------------------------------------------------------------------
// Tunable proportions
// ---------------------------------------------------------------------------

constexpr int ColumnCount = 7;

constexpr double CardAspect = 1.40;       // card height / card width
constexpr double ColumnGapRatio = 0.16;   // gap between columns / card width
constexpr double SideMarginRatio = 0.02;  // of content width
constexpr double VerticalMarginRatio = 0.02; // of content height
constexpr double RowGapRatio = 0.06;      // between rows / card height
constexpr double CardScaleFactor = 0.74;  // compact cards to leave more room for long tableau stacks

// Text and controls.
constexpr double FontRatio = 0.12;        // control font / card height
constexpr int MinFontPx = 11;             // controls are never smaller
constexpr double ControlsHeightFactor = 2.0; // controls row height / font
constexpr double StatusHeightFactor = 2.0;   // status row height / font

// Vertical distance between the tops of overlapping cards, as a fraction of
// the card height. "Preferred" is used when there is plenty of room, "soft"
// is the readable floor, "hard" is the last resort for very long columns.
constexpr double FaceDownPreferred = 0.12;
constexpr double FaceUpPreferred = 0.21;
constexpr double FaceDownSoft = 0.06;
constexpr double FaceUpSoft = 0.17;
constexpr double FaceDownHard = 0.035;
constexpr double FaceUpHard = 0.09;

// The longest possible column: 6 face-down cards plus a 13-card King-to-Ace
// run. The layout always leaves room for this at the hard floors.
constexpr int MaxFaceDown = 6;
constexpr int MaxFaceUp = 13;

// Absolute floors.
constexpr int MinCardWidth = 20;
constexpr int MinRowGapPx = 4;
constexpr int MinColumnGapPx = 4;
constexpr int MinMarginXPx = 6;
constexpr int MinMarginYPx = 4;

// ---------------------------------------------------------------------------
// Window size policy
// ---------------------------------------------------------------------------

// The face-up strip is the visible height of a covered face-up card at the
// soft floor. A window is "comfortable" when that strip is at least
// ComfortableSoftStripPx logical pixels; FloorSoftStripPx is the smallest the
// application will ever force the window down to.
constexpr double ComfortableSoftStripPx = 14.0;
constexpr double FloorSoftStripPx = 10.0;

constexpr int DefaultMaxWindowWidth = 1760;
constexpr double DefaultScreenFraction = 0.92;

// ---------------------------------------------------------------------------
// Results
// ---------------------------------------------------------------------------

struct Size {
  int width;
  int height;
};

struct Metrics {
  int contentWidth = 0;
  int contentHeight = 0;

  int cardWidth = 0;
  int cardHeight = 0;
  int columnGap = 0;
  int columnPitch = 0; // cardWidth + columnGap
  int boardLeft = 0;   // x of column 0
  int boardWidth = 0;  // 7 columns plus gaps

  int marginX = 0;
  int marginY = 0;
  int rowGap = 0;

  int controlsY = 0;
  int controlsHeight = 0;
  int pilesY = 0;
  int tableauY = 0;
  int tableauHeight = 0;
  int statusY = 0;
  int statusHeight = 0;

  // Controls and status text.
  int controlFontPx = 0;
  int controlPaddingV = 0;
  int controlPaddingH = 0;
  int controlRadius = 0;
  int controlSpacing = 0;
  int statusFontPx = 0;
  int statusPadding = 0;

  // Card text and decoration.
  int rankFontPx = 0;
  int backFontPx = 0;
  int stockFontPx = 0;
  int glyphFontPx = 0;
  int labelFontPx = 0;
  int borderPx = 1;
  int radiusPx = 3;

  // False when the content area is too small for the layout to honour its
  // hard floors (only possible below the smallest supported window).
  bool fits = false;
};

// Distance between the tops of consecutive cards in one column.
struct Offsets {
  double faceDown;
  double faceUp;
};

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

namespace detail {

inline int roundInt(double value) { return static_cast<int>(std::lround(value)); }

struct Derived {
  int cardWidth;
  int cardHeight;
  int columnGap;
  int marginX;
  int marginY;
  int rowGap;
  int fontPx;
  int controlsHeight;
  int statusHeight;
  int hardOffsets;
  double verticalNeed;
  double horizontalNeed;
};

inline Derived derive(int cardWidth, int contentWidth, int contentHeight) {
  Derived d{};
  d.cardWidth = cardWidth;
  d.cardHeight = roundInt(cardWidth * CardAspect);
  d.columnGap = std::max(MinColumnGapPx, roundInt(ColumnGapRatio * cardWidth));

  // Margins decide whether a card fits using their exact (unrounded) size, so
  // rounding can never make the card size jump as the window grows; they are
  // rounded down for placement, which can only make the layout fit better.
  const double exactMarginX =
      std::max<double>(MinMarginXPx, SideMarginRatio * contentWidth);
  const double exactMarginY =
      std::max<double>(MinMarginYPx, VerticalMarginRatio * contentHeight);
  d.marginX = static_cast<int>(std::floor(exactMarginX + 1e-9));
  d.marginY = static_cast<int>(std::floor(exactMarginY + 1e-9));
  d.rowGap = std::max(MinRowGapPx, roundInt(RowGapRatio * d.cardHeight));
  d.fontPx = std::max(MinFontPx, roundInt(FontRatio * d.cardHeight));
  d.controlsHeight = roundInt(ControlsHeightFactor * d.fontPx);
  d.statusHeight = roundInt(StatusHeightFactor * d.fontPx);

  // Room the longest possible column needs below its first card.
  d.hardOffsets = static_cast<int>(
      std::ceil((MaxFaceDown * FaceDownHard + (MaxFaceUp - 1) * FaceUpHard) *
                d.cardHeight));

  d.verticalNeed = 2.0 * exactMarginY + d.controlsHeight + d.rowGap +
                   d.cardHeight + d.rowGap + d.cardHeight + d.hardOffsets +
                   d.rowGap + d.statusHeight;
  d.horizontalNeed = ColumnCount * d.cardWidth +
                     (ColumnCount - 1) * d.columnGap + 2.0 * exactMarginX;

  return d;
}

} // namespace detail

// Lays the board out inside a content area of the given size (logical
// pixels): the largest card for which the controls, the piles row, the
// longest possible column and the status row all fit.
inline Metrics computeMetrics(int contentWidth, int contentHeight) {
  using detail::derive;
  using detail::roundInt;

  Metrics m;
  m.contentWidth = contentWidth;
  m.contentHeight = contentHeight;

  const int widest = std::max(MinCardWidth, contentWidth / ColumnCount);

  int chosen = MinCardWidth;
  bool fits = false;

  for (int candidate = widest; candidate >= MinCardWidth; --candidate) {
    // Deliberately use cards a little smaller than the absolute maximum fit.
    // The recovered space improves the long-tableau view and keeps the top
    // controls from dominating the CRT.
    const int width =
        std::max(MinCardWidth, roundInt(candidate * CardScaleFactor));
    const detail::Derived d = derive(width, contentWidth, contentHeight);

    if (d.verticalNeed <= contentHeight && d.horizontalNeed <= contentWidth) {
      chosen = width;
      fits = true;
      break;
    }
  }

  const detail::Derived d = derive(chosen, contentWidth, contentHeight);

  m.fits = fits;
  m.cardWidth = d.cardWidth;
  m.cardHeight = d.cardHeight;
  m.columnGap = d.columnGap;
  m.columnPitch = d.cardWidth + d.columnGap;
  m.marginX = d.marginX;
  m.marginY = d.marginY;
  m.rowGap = d.rowGap;

  // The seven columns are centred horizontally.
  m.boardWidth = ColumnCount * d.cardWidth + (ColumnCount - 1) * d.columnGap;
  m.boardLeft = std::max(0, (contentWidth - m.boardWidth) / 2);

  // Rows from the top: controls, piles, tableau; the status row sits at the
  // bottom and the tableau takes all the room in between.
  m.controlsY = d.marginY;
  m.controlsHeight = d.controlsHeight;
  m.pilesY = m.controlsY + m.controlsHeight + d.rowGap;
  m.tableauY = m.pilesY + d.cardHeight + d.rowGap;

  m.statusHeight = d.statusHeight;
  m.statusY = std::max(m.tableauY, contentHeight - d.marginY - m.statusHeight);
  m.tableauHeight =
      std::max(d.cardHeight, m.statusY - d.rowGap - m.tableauY);

  // Controls and status text.
  m.controlFontPx = d.fontPx;
  m.controlPaddingV = std::max(2, roundInt(0.30 * d.fontPx));
  m.controlPaddingH = std::max(4, roundInt(1.08 * d.fontPx));
  m.controlRadius = std::max(2, roundInt(0.38 * d.fontPx));
  m.controlSpacing = std::max(4, roundInt(0.5 * d.fontPx));
  m.statusFontPx = d.fontPx;
  m.statusPadding = std::max(2, roundInt(0.27 * d.fontPx));

  // Card text and decoration keep the proportions of the original 124 px
  // tall card.
  const double h = d.cardHeight;
  m.rankFontPx = std::max(9, roundInt(h * 25.0 / 124.0));
  m.backFontPx = std::max(10, roundInt(h * 35.0 / 124.0));
  m.stockFontPx = std::max(9, roundInt(h * 23.0 / 124.0));
  m.glyphFontPx = std::max(10, roundInt(h * 30.0 / 124.0));
  m.labelFontPx = std::max(8, roundInt(h * 15.0 / 124.0));
  m.borderPx = std::max(1, roundInt(h / 124.0));
  m.radiusPx = std::max(3, roundInt(h * 9.0 / 124.0));

  return m;
}

// x coordinate of a column (0-6) in content-area coordinates.
inline int columnX(const Metrics &m, int column) {
  return m.boardLeft + column * m.columnPitch;
}

// ---------------------------------------------------------------------------
// Column overlap
// ---------------------------------------------------------------------------

// How far apart the tops of consecutive cards are in a column that holds
// `faceDown` face-down cards (shown first, at the top) and `faceUp` face-up
// cards. Short columns use the preferred overlap; as a column grows the
// face-down strips shrink first, then the face-up strips shrink to the soft
// floor, and only then do both shrink towards the hard floors. The column
// always fits in the tableau area for any legal column (at most 6 + 13 cards).
inline Offsets columnOffsets(const Metrics &m, int faceDown, int faceUp) {
  const double h = m.cardHeight;
  const double room = std::max(0, m.tableauHeight - m.cardHeight);
  const int upGaps = std::max(0, faceUp - 1);

  const double downPreferred = FaceDownPreferred * h;
  const double upPreferred = FaceUpPreferred * h;
  const double downSoft = FaceDownSoft * h;
  const double upSoft = FaceUpSoft * h;
  const double downHard = FaceDownHard * h;
  const double upHard = FaceUpHard * h;

  auto need = [&](double down, double up) {
    return faceDown * down + upGaps * up;
  };

  // 1. Plenty of room.
  if (need(downPreferred, upPreferred) <= room) {
    return Offsets{downPreferred, upPreferred};
  }

  // 2. Shrink the face-down strips towards their soft floor.
  if (need(downSoft, upPreferred) <= room) {
    const double down = (room - upGaps * upPreferred) / faceDown;
    return Offsets{std::min(downPreferred, std::max(downSoft, down)),
                   upPreferred};
  }

  // 3. Shrink the face-up strips towards their soft floor.
  if (need(downSoft, upSoft) <= room) {
    const double up = upGaps > 0 ? (room - faceDown * downSoft) / upGaps
                                 : upPreferred;
    return Offsets{downSoft, std::min(upPreferred, std::max(upSoft, up))};
  }

  // 4. Shrink both towards the hard floors.
  const double softNeed = need(downSoft, upSoft);
  const double hardNeed = need(downHard, upHard);

  if (hardNeed <= room) {
    const double span = softNeed - hardNeed;
    const double k = span > 1e-12 ? (softNeed - room) / span : 1.0;
    return Offsets{downSoft + k * (downHard - downSoft),
                   upSoft + k * (upHard - upSoft)};
  }

  // 5. Only below the smallest supported window: scale to fit regardless.
  const double scale = hardNeed > 0.0 ? room / hardNeed : 0.0;
  return Offsets{downHard * scale, upHard * scale};
}

// Top edge of the card at `indexFromTop` (0 = the first, deepest card) in a
// column with `faceDown` face-down cards.
inline int cardTop(const Offsets &offsets, int faceDown, int indexFromTop) {
  const int downSteps = std::min(indexFromTop, faceDown);
  const int upSteps = std::max(0, indexFromTop - faceDown);

  return detail::roundInt(downSteps * offsets.faceDown +
                          upSteps * offsets.faceUp);
}

// ---------------------------------------------------------------------------
// Window size policy
// ---------------------------------------------------------------------------

// Size of the CRT content area for a window of the given size.
//
// Rounded down, so it is never larger than the area TerminalFrame actually
// gives the game (which rounds the area's edges to the nearest pixel and so is
// at most one pixel larger). A layout computed for this size therefore always
// fits, and the size never shrinks as the window grows.
inline Size contentSizeForWindow(int windowWidth, int windowHeight) {
  const TerminalGeometry::Fit fit =
      TerminalGeometry::fitArt(windowWidth, windowHeight);

  return Size{static_cast<int>(
                  std::floor(TerminalGeometry::ContentRect.w * fit.scale +
                             1e-9)),
              static_cast<int>(
                  std::floor(TerminalGeometry::ContentRect.h * fit.scale +
                             1e-9))};
}

// The window with the artwork's aspect ratio and the given width.
inline Size windowSizeForWidth(int width) {
  const int height = (width * TerminalGeometry::ArtHeight +
                      TerminalGeometry::ArtWidth - 1) /
                     TerminalGeometry::ArtWidth;
  return Size{width, height};
}

// Visible height of a covered face-up card at the soft floor, in a window of
// the given width (with the artwork's aspect ratio).
inline double softStripForWindowWidth(int width) {
  const Size window = windowSizeForWidth(width);
  const Size content = contentSizeForWindow(window.width, window.height);
  const Metrics m = computeMetrics(content.width, content.height);

  return FaceUpSoft * m.cardHeight;
}

// Smallest window (with the artwork's aspect ratio) whose soft strip is at
// least `stripPx`.
inline Size smallestWindowForSoftStrip(double stripPx) {
  int low = 100;
  int high = 8000;

  while (low < high) {
    const int middle = low + (high - low) / 2;

    if (softStripForWindowWidth(middle) >= stripPx) {
      high = middle;
    } else {
      low = middle + 1;
    }
  }

  return windowSizeForWidth(low);
}

inline Size comfortableWindowSize() {
  static const Size size = smallestWindowForSoftStrip(ComfortableSoftStripPx);
  return size;
}

inline Size floorWindowSize() {
  static const Size size = smallestWindowForSoftStrip(FloorSoftStripPx);
  return size;
}

// Content metrics used before the first real layout pass.
inline Metrics nominalMetrics() {
  const Size window = comfortableWindowSize();
  const Size content = contentSizeForWindow(window.width, window.height);

  return computeMetrics(content.width, content.height);
}

// The minimum window size to enforce on a screen whose usable window area
// (screen minus taskbar and window frame) is clientWidth x clientHeight.
//
// When the screen can show the comfortable size, that is the minimum, so the
// window can never be shrunk below readable. A smaller screen gets the largest
// window it can show, but never less than the floor, so the window is still
// usable (and, below the floor, slightly larger than the screen).
inline Size minimumWindowSize(int clientWidth, int clientHeight) {
  const Size comfortable = comfortableWindowSize();
  const Size floorSize = floorWindowSize();

  if (clientWidth >= comfortable.width && clientHeight >= comfortable.height) {
    return comfortable;
  }

  int width = std::min(
      clientWidth,
      static_cast<int>(std::floor(
          clientHeight * static_cast<double>(TerminalGeometry::ArtWidth) /
          TerminalGeometry::ArtHeight)));

  while (width > 0 && windowSizeForWidth(width).height > clientHeight) {
    --width;
  }

  if (width <= floorSize.width) {
    return floorSize;
  }

  return windowSizeForWidth(width);
}

// A sensible first window size: the largest window with the artwork's aspect
// ratio that fits DefaultScreenFraction of the available screen area, capped
// at DefaultMaxWindowWidth, and never smaller than `minimum`.
inline Size defaultWindowSize(int availableWidth, int availableHeight,
                              const Size &minimum) {
  const double widthLimit = std::min(
      static_cast<double>(DefaultMaxWindowWidth),
      std::min(DefaultScreenFraction * availableWidth,
               DefaultScreenFraction * availableHeight *
                   TerminalGeometry::ArtWidth / TerminalGeometry::ArtHeight));

  const Size size = windowSizeForWidth(detail::roundInt(widthLimit));

  if (size.width < minimum.width || size.height < minimum.height) {
    return minimum;
  }

  return size;
}

} // namespace BoardLayout

#endif
