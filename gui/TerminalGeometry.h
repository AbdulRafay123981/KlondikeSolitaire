#ifndef TERMINALGEOMETRY_H
#define TERMINALGEOMETRY_H

// Screen geometry of the RobCo terminal background artwork.
//
// All values are in pixels of the artwork as stored in
// resources/terminal_background.png: the supplied 2130 x 1198 image with its
// leftmost 10 columns removed, giving 2120 x 1198.
//
// This header deliberately has no Qt dependency, so the mapping maths can be
// tested with a plain C++ compiler. To move or resize the area the game
// occupies inside the CRT, change only the constants below.

namespace TerminalGeometry {

struct Rect {
  double x;
  double y;
  double w;
  double h;
};

constexpr int ArtWidth = 2120;
constexpr int ArtHeight = 1198;

// The illuminated CRT glass, measured from the artwork (about +/- 5 px).
// The glass is slightly barrel-shaped; this is its bounding box.
constexpr Rect GlassRect{469.0, 133.0, 1167.0, 822.0};

// Approximate corner radius of the glass (its corners are slightly elliptical).
constexpr double GlassCornerRadius = 110.0;

// The area the game interface may use: the glass inset by about 58 px so
// content stays clear of the rounded corners and the dark rim.
constexpr Rect ContentRect{527.0, 188.0, 1051.0, 712.0};

// How the artwork is placed inside a widget: scaled uniformly, then centred.
struct Fit {
  double scale;
  double offsetX;
  double offsetY;
};

// Largest uniform scale at which the whole artwork fits inside a widget of the
// given size. The artwork is centred; any remaining space is letterbox.
inline Fit fitArt(double widgetWidth, double widgetHeight) {
  if (widgetWidth <= 0.0 || widgetHeight <= 0.0) {
    return Fit{0.0, 0.0, 0.0};
  }

  const double scaleX = widgetWidth / ArtWidth;
  const double scaleY = widgetHeight / ArtHeight;
  const double scale = scaleX < scaleY ? scaleX : scaleY;

  return Fit{scale, (widgetWidth - ArtWidth * scale) / 2.0,
             (widgetHeight - ArtHeight * scale) / 2.0};
}

// Maps a rectangle given in artwork pixels to widget coordinates.
inline Rect mapRect(const Rect &artRect, const Fit &fit) {
  return Rect{fit.offsetX + artRect.x * fit.scale,
              fit.offsetY + artRect.y * fit.scale, artRect.w * fit.scale,
              artRect.h * fit.scale};
}

} // namespace TerminalGeometry

#endif
