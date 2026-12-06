#ifndef TERMINALFRAME_H
#define TERMINALFRAME_H

#include <QPixmap>
#include <QRect>
#include <QWidget>

class QLabel;
class QPaintEvent;
class QResizeEvent;
class QTimer;

// Paints the RobCo terminal artwork scaled to fit the widget while preserving
// its aspect ratio (any spare space is dark letterbox), and keeps a child
// content widget aligned with the illuminated CRT area of the artwork.
//
// Nothing here knows about the game: callers place their own widgets inside
// contentHost(). The screen geometry constants live in TerminalGeometry.h.
class TerminalFrame : public QWidget {
public:
  explicit TerminalFrame(QWidget *parent = nullptr);

  // Widget kept exactly over the CRT content area; add game widgets to it.
  QWidget *contentHost() const { return host; }

  // Where the artwork and the content area currently are, in this widget's
  // coordinates.
  QRect artRect() const { return artArea; }
  QRect contentRect() const { return contentArea; }

  bool backgroundLoaded() const { return !background.isNull(); }

protected:
  void resizeEvent(QResizeEvent *event) override;
  void paintEvent(QPaintEvent *event) override;

private:
  void recalculate();
  void rebuildScaledBackground(Qt::TransformationMode mode);
  void rebuildScaledGlassOverlay(Qt::TransformationMode mode);

  QWidget *host = nullptr;
  QLabel *glassOverlay = nullptr;
  QTimer *smoothTimer = nullptr;

  QPixmap background;
  QPixmap scaledBackground;
  QPixmap glassReflection;
  QPixmap scaledGlassReflection;
  qreal scaledForRatio = 0.0;

  QRect artArea;
  QRect contentArea;
};

#endif
