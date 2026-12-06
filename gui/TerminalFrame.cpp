#include "TerminalFrame.h"

#include "TerminalGeometry.h"

#include <QColor>
#include <QLabel>
#include <QDebug>
#include <QGraphicsOpacityEffect>
#include <QPainter>
#include <QResizeEvent>
#include <QSize>
#include <QTimer>

namespace {

const char *const BackgroundResource = ":/terminal/terminal_background.png";
const char *const GlassOverlayResource = ":/terminal/Overlay.png";

// While the window is being resized the background is rescaled with a cheap
// filter; this long after the last resize it is rescaled smoothly.
const int SmoothDelayMs = 80;

// Average colour of the artwork's outer border, so the letterbox bars blend
// into the picture.
QColor letterboxColor() { return QColor(0x09, 0x07, 0x04); }

// Rounds each edge (not the size) so adjacent rectangles never gain or lose a
// pixel to rounding.
QRect toPixelRect(const TerminalGeometry::Rect &rect) {
  const int left = qRound(rect.x);
  const int top = qRound(rect.y);
  const int right = qRound(rect.x + rect.w);
  const int bottom = qRound(rect.y + rect.h);

  return QRect(left, top, right - left, bottom - top);
}

} // namespace

TerminalFrame::TerminalFrame(QWidget *parent) : QWidget(parent) {
  host = new QWidget(this);
  host->setObjectName("terminalContentHost");
  host->setAttribute(Qt::WA_TranslucentBackground);
  host->setAutoFillBackground(false);

  // The reflection-only PNG sits above the game widgets. Its own alpha
  // channel controls the glare strength, so no extra opacity effect is needed.
  glassOverlay = new QLabel(this);
  glassOverlay->setObjectName("terminalGlassOverlay");
  glassOverlay->setAttribute(Qt::WA_TransparentForMouseEvents);
  glassOverlay->setAttribute(Qt::WA_TranslucentBackground);
  glassOverlay->setStyleSheet("background: transparent; border: none;");
  glassOverlay->setScaledContents(false);

  // Keep the reflection visible while letting the cards and felt show through
  // more clearly. The PNG's own alpha still shapes the reflection.
  auto *glassEffect = new QGraphicsOpacityEffect(glassOverlay);
  glassEffect->setOpacity(0.82);
  glassOverlay->setGraphicsEffect(glassEffect);

  if (!glassReflection.load(GlassOverlayResource)) {
    qWarning() << "TerminalFrame: could not load" << GlassOverlayResource
               << "- the game will be shown without glass reflections.";
  }

  smoothTimer = new QTimer(this);
  smoothTimer->setSingleShot(true);
  smoothTimer->setInterval(SmoothDelayMs);
  connect(smoothTimer, &QTimer::timeout, this, [this]() {
    rebuildScaledBackground(Qt::SmoothTransformation);
    rebuildScaledGlassOverlay(Qt::SmoothTransformation);
    update();
  });

  if (!background.load(BackgroundResource)) {
    qWarning() << "TerminalFrame: could not load" << BackgroundResource
               << "- showing a plain dark background instead.";
    background = QPixmap();
  } else if (background.size() !=
             QSize(TerminalGeometry::ArtWidth, TerminalGeometry::ArtHeight)) {
    qWarning() << "TerminalFrame: background is" << background.size()
               << "but TerminalGeometry.h expects"
               << QSize(TerminalGeometry::ArtWidth, TerminalGeometry::ArtHeight)
               << "- the game may not line up with the screen.";
  }

  recalculate();
  host->setGeometry(contentArea);
  glassOverlay->setGeometry(artArea);
  rebuildScaledGlassOverlay(Qt::SmoothTransformation);
  glassOverlay->raise();
}

void TerminalFrame::recalculate() {
  if (background.isNull()) {
    // Without the artwork the game simply uses the whole widget.
    artArea = rect();
    contentArea = rect();
    return;
  }

  const TerminalGeometry::Fit fit = TerminalGeometry::fitArt(width(), height());

  const TerminalGeometry::Rect fullArt{
      0.0, 0.0, static_cast<double>(TerminalGeometry::ArtWidth),
      static_cast<double>(TerminalGeometry::ArtHeight)};

  artArea = toPixelRect(TerminalGeometry::mapRect(fullArt, fit));
  contentArea = toPixelRect(
      TerminalGeometry::mapRect(TerminalGeometry::ContentRect, fit));
}

void TerminalFrame::rebuildScaledBackground(Qt::TransformationMode mode) {
  if (background.isNull() || artArea.isEmpty()) {
    scaledBackground = QPixmap();
    return;
  }

  // Scale to physical pixels so the picture stays sharp on high-DPI displays.
  const qreal ratio = devicePixelRatioF();
  const QSize target = artArea.size() * ratio;

  scaledBackground = background.scaled(target, Qt::IgnoreAspectRatio, mode);
  scaledBackground.setDevicePixelRatio(ratio);
  scaledForRatio = ratio;
}

void TerminalFrame::rebuildScaledGlassOverlay(Qt::TransformationMode mode) {
  if (glassReflection.isNull() || artArea.isEmpty()) {
    scaledGlassReflection = QPixmap();
    glassOverlay->clear();
    return;
  }

  // Fit the reflection layer to the exact same artwork rectangle as the
  // background. This also accommodates a slightly different source width.
  const qreal ratio = devicePixelRatioF();
  const QSize target = artArea.size() * ratio;
  scaledGlassReflection =
      glassReflection.scaled(target, Qt::IgnoreAspectRatio, mode);
  scaledGlassReflection.setDevicePixelRatio(ratio);
  glassOverlay->setPixmap(scaledGlassReflection);
}

void TerminalFrame::resizeEvent(QResizeEvent *event) {
  QWidget::resizeEvent(event);

  recalculate();

  // The first picture is drawn smoothly. After that a cheap scaling keeps up
  // with a resize drag, and a smooth one follows when the resizing stops.
  const bool first = scaledBackground.isNull();

  if (!background.isNull()) {
    rebuildScaledBackground(first ? Qt::SmoothTransformation
                                  : Qt::FastTransformation);

    if (!first) {
      smoothTimer->start();
    }
  }

  host->setGeometry(contentArea);
  glassOverlay->setGeometry(artArea);
  rebuildScaledGlassOverlay(first ? Qt::SmoothTransformation
                                  : Qt::FastTransformation);
  glassOverlay->raise();
}

void TerminalFrame::paintEvent(QPaintEvent *) {
  QPainter painter(this);
  painter.fillRect(rect(), letterboxColor());

  if (background.isNull()) {
    return;
  }

  // The widget may have moved to a screen with a different pixel ratio.
  if (scaledBackground.isNull() ||
      !qFuzzyCompare(scaledForRatio, devicePixelRatioF())) {
    rebuildScaledBackground(Qt::SmoothTransformation);
  }

  if (!scaledBackground.isNull()) {
    painter.drawPixmap(artArea.topLeft(), scaledBackground);
  }
}
