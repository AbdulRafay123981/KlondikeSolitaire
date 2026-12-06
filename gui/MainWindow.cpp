#include "MainWindow.h"

#include "TerminalFrame.h"

#include <QApplication>
#include <QDebug>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QFont>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMimeData>
#include <QMouseEvent>
#include <QPalette>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QPixmap>
#include <QResizeEvent>
#include <QScreen>
#include <QShowEvent>
#include <QStyleHints>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <QWindow>

#include <algorithm>
#include <functional>

namespace {

// When true, the computed layout and how long each relayout takes are printed
// to the console. Meant for tuning and for reporting problems.
constexpr bool LogLayoutMetrics = false;

// After the table is resized, the board is laid out again once the size has
// stopped changing for this long.
constexpr int RelayoutDelayMs = 40;

} // namespace

// --------------------------------------------------
// Draggable card button
// --------------------------------------------------

class CardButton : public QPushButton {
public:
  using DropHandler = std::function<void(const QString &)>;

  CardButton(const QString &text, const QString &source, DropHandler handler,
             QWidget *parent = nullptr)
      : QPushButton(text, parent), source_(source),
        handler_(std::move(handler)) {
    setAcceptDrops(true);
    setCursor(source_.isEmpty() ? Qt::PointingHandCursor : Qt::OpenHandCursor);
  }

  const QString &dragSource() const { return source_; }

protected:
  void paintEvent(QPaintEvent *) override {
    const QString label = text();
    const QStringList candidate = label.split('\n');
    const bool cardFace = candidate.size() == 2 &&
        (candidate[1] == "♥" || candidate[1] == "♦" ||
         candidate[1] == "♠" || candidate[1] == "♣");
    if (label != "◆" && !cardFace) {
      QPainter painter(this);
      painter.setRenderHint(QPainter::Antialiasing);
      const QRectF r = rect().adjusted(1, 1, -1, -1);
      painter.setPen(QPen(QColor("#52785d"), std::max(1, width() / 90)));
      painter.setBrush(QColor("#0b211a"));
      painter.drawRoundedRect(r, std::max<qreal>(3.0, width() * 0.07),
                              std::max<qreal>(3.0, width() * 0.07));
      painter.setPen(QColor("#a7c99b"));
      QFont f = painter.font();
      f.setPixelSize(std::max(9, width() / 5));
      f.setBold(true);
      painter.setFont(f);
      painter.drawText(r, Qt::AlignCenter, label);
      return;
    }
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF r = rect().adjusted(1, 1, -1, -1);
    const qreal radius = std::max<qreal>(3.0, width() * 0.07);
    QPainterPath clip;
    clip.addRoundedRect(r, radius, radius);
    painter.setClipPath(clip);
    if (label == "◆") {
      painter.fillRect(r, QColor("#102d22"));
      painter.setPen(QPen(QColor("#244d35"), std::max(1, width() / 24)));
      const int step = std::max(8, width() / 4);
      for (int x = -height(); x < width() + height(); x += step)
        painter.drawLine(x, 0, x + height(), height());
      painter.setPen(QPen(QColor("#789b65"), std::max(1, width() / 70)));
      painter.drawRoundedRect(r.adjusted(2, 2, -2, -2), radius, radius);
      return;
    }
    const QStringList parts = label.split('\n');
    const QString rank = parts.value(0);
    const QString suit = parts.value(1);
    const bool red = suit == "♥" || suit == "♦";
    const QColor ink = red ? QColor("#a94b3d") : QColor("#183b2a");
    painter.fillRect(r, QColor("#ded8bd"));
    painter.setPen(QPen(QColor("#59664a"), std::max(1, width() / 90)));
    painter.drawRoundedRect(r.adjusted(1, 1, -1, -1), radius, radius);
    const int cornerFont = std::max(9, width() / 5);
    QFont corner = painter.font();
    corner.setPixelSize(cornerFont);
    corner.setBold(true);
    painter.setFont(corner);
    painter.setPen(ink);
    const int margin = std::max(3, width() / 14);
    const int cornerHeight = std::max(cornerFont + 2, height() / 5);
    painter.drawText(QRectF(margin, margin, width() / 3.0, cornerHeight),
                     Qt::AlignLeft | Qt::AlignTop, rank);
    painter.drawText(QRectF(margin, margin + cornerFont, width() / 3.0, cornerHeight),
                     Qt::AlignLeft | Qt::AlignTop, suit);
    painter.save();
    painter.translate(width(), height());
    painter.rotate(180);
    painter.drawText(QRectF(margin, margin, width() / 3.0, cornerHeight),
                     Qt::AlignLeft | Qt::AlignTop, rank);
    painter.drawText(QRectF(margin, margin + cornerFont, width() / 3.0, cornerHeight),
                     Qt::AlignLeft | Qt::AlignTop, suit);
    painter.restore();
    QFont large = painter.font();
    large.setPixelSize(std::max(15, static_cast<int>(height() * 0.34)));
    large.setBold(false);
    painter.setFont(large);
    painter.drawText(r, Qt::AlignCenter, suit);
  }

  void mousePressEvent(QMouseEvent *event) override {
    dragged_ = false;

    if (event->button() == Qt::LeftButton) {
      pressPosition_ = event->position().toPoint();
    }

    QPushButton::mousePressEvent(event);
  }

  void mouseMoveEvent(QMouseEvent *event) override {
    if (!source_.isEmpty() && (event->buttons() & Qt::LeftButton) &&
        (event->position().toPoint() - pressPosition_).manhattanLength() >=
            QApplication::startDragDistance()) {

      dragged_ = true;

      QDrag *drag = new QDrag(this);
      QMimeData *mime = new QMimeData();

      mime->setText(source_);
      drag->setMimeData(mime);

      // A tableau card's logical sequence is this card plus every card
      // with a greater stack position. Collect CardButton objects directly
      // from the column's QObject child list; do not search via QPushButton,
      // because Qt's typed child search can omit this locally-declared subclass
      // when it has no Q_OBJECT macro.
      QWidget *column = parentWidget();
      const QStringList sourceParts = source_.split('|');
      bool sourceColumnOk = false;
      bool sourcePositionOk = false;
      const int sourceColumn =
          sourceParts.size() == 3 ? sourceParts[1].toInt(&sourceColumnOk) : -1;
      const int sourcePosition =
          sourceParts.size() == 3 ? sourceParts[2].toInt(&sourcePositionOk) : -1;

      QList<CardButton *> sequenceCards;
      QRect sequenceBounds = geometry();

      if (column && sourceParts.size() == 3 &&
          sourceParts[0] == "tableau" && sourceColumnOk &&
          sourcePositionOk) {
        for (QObject *child : column->children()) {
          auto *cardButton = dynamic_cast<CardButton *>(child);
          if (!cardButton) continue;

          const QStringList parts = cardButton->dragSource().split('|');
          if (parts.size() != 3 || parts[0] != "tableau") continue;

          bool colOk = false;
          bool posOk = false;
          const int col = parts[1].toInt(&colOk);
          const int pos = parts[2].toInt(&posOk);

          if (colOk && posOk && col == sourceColumn &&
              pos >= sourcePosition) {
            sequenceCards.append(cardButton);
            sequenceBounds = sequenceBounds.united(cardButton->geometry());
          }
        }
      }

      // Always include the dragged widget, even if a future widget hierarchy
      // change means it was not found in the parent's child list.
      if (!sequenceCards.contains(this)) {
        sequenceCards.append(this);
        sequenceBounds = sequenceBounds.united(geometry());
      }

      // Preserve the actual on-screen overlap and paint order. The deeper
      // cards have smaller y coordinates and must be painted first.
      std::sort(sequenceCards.begin(), sequenceCards.end(),
                [](const CardButton *a, const CardButton *b) {
                  return a->y() < b->y();
                });

      QPixmap dragPixmap(sequenceBounds.size());
      dragPixmap.fill(Qt::transparent);
      QPainter dragPainter(&dragPixmap);
      dragPainter.setRenderHint(QPainter::Antialiasing);

      for (CardButton *cardButton : sequenceCards) {
        dragPainter.drawPixmap(
            cardButton->geometry().topLeft() - sequenceBounds.topLeft(),
            cardButton->grab());
      }
      dragPainter.end();

      drag->setPixmap(dragPixmap);
      drag->setHotSpot(geometry().topLeft() - sequenceBounds.topLeft() +
                       pressPosition_);
      drag->exec(Qt::MoveAction);
      return;
    }

    QPushButton::mouseMoveEvent(event);
  }

  void mouseReleaseEvent(QMouseEvent *event) override {
    if (dragged_) {
      dragged_ = false;
      event->accept();
      return;
    }

    QPushButton::mouseReleaseEvent(event);
  }

  void dragEnterEvent(QDragEnterEvent *event) override {
    if (event->mimeData()->hasText()) {
      event->acceptProposedAction();
    }
  }

  void dropEvent(QDropEvent *event) override {
    if (event->mimeData()->hasText() && handler_) {
      handler_(event->mimeData()->text());
      event->acceptProposedAction();
    }
  }

private:
  QString source_;
  DropHandler handler_;
  QPoint pressPosition_;
  bool dragged_ = false;
};

// --------------------------------------------------
// Drop area for empty tableau columns
// --------------------------------------------------

class DropArea : public QWidget {
public:
  using DropHandler = std::function<void(const QString &)>;

  DropArea(DropHandler handler, QWidget *parent = nullptr)
      : QWidget(parent), handler_(std::move(handler)) {
    setAcceptDrops(true);
  }

protected:
  void dragEnterEvent(QDragEnterEvent *event) override {
    if (event->mimeData()->hasText()) {
      event->acceptProposedAction();
    }
  }

  void dropEvent(QDropEvent *event) override {
    if (event->mimeData()->hasText() && handler_) {
      handler_(event->mimeData()->text());
      event->acceptProposedAction();
    }
  }

private:
  DropHandler handler_;
};

// --------------------------------------------------
// The table the game is laid out on
// --------------------------------------------------

class GameTable : public QWidget {
public:
  using ResizeHandler = std::function<void()>;

  explicit GameTable(ResizeHandler handler, QWidget *parent = nullptr)
      : QWidget(parent), handler_(std::move(handler)) {}

protected:
  void resizeEvent(QResizeEvent *event) override {
    QWidget::resizeEvent(event);

    if (handler_) {
      handler_();
    }
  }

private:
  ResizeHandler handler_;
};

// --------------------------------------------------
// Main window
// --------------------------------------------------

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {

  board.initialize();

  buildInterface();
  refresh();

  setWindowTitle("Klondike Solitaire");

  // Window sizing comes from the artwork and the screen rather than fixed
  // numbers: the minimum keeps the cards readable (or as large as this screen
  // allows), and the first size fills most of the available area.
  updateMinimumSize();

  BoardLayout::Size initial{minimumWidth(), minimumHeight()};

  if (const QScreen *screen = QGuiApplication::primaryScreen()) {
    const QSize available = screen->availableGeometry().size();

    initial = BoardLayout::defaultWindowSize(available.width(),
                                             available.height(), initial);
  }

  resize(initial.width, initial.height);
}

void MainWindow::buildInterface() {
  metrics = BoardLayout::nominalMetrics();

  relayoutTimer = new QTimer(this);
  relayoutTimer->setSingleShot(true);
  relayoutTimer->setInterval(RelayoutDelayMs);
  connect(relayoutTimer, &QTimer::timeout, this, [this]() { applyLayout(); });

  // Everything on the table is positioned by applyLayout() from the size of
  // the table, so the table itself uses no layouts.
  GameTable *central = new GameTable([this]() { scheduleLayout(); }, this);
  central->setObjectName("gameTable");
  gameTable = central;

  appliedTableStyle = tableStyleSheet();
  central->setStyleSheet(appliedTableStyle);

  // Toolbar
  controlsBar = new QWidget(central);
  controlsLayout = new QHBoxLayout(controlsBar);
  controlsLayout->setContentsMargins(0, 0, 0, 0);

  QPushButton *newGameButton = new QPushButton("New Game");
  QPushButton *undoButton = new QPushButton("Undo");
  QPushButton *redoButton = new QPushButton("Redo");

  drawOneButton = new QPushButton("Draw 1");
  drawThreeButton = new QPushButton("Draw 3");

  drawOneButton->setCheckable(true);
  drawThreeButton->setCheckable(true);
  drawOneButton->setChecked(true);

  controlsLayout->addWidget(newGameButton);
  controlsLayout->addWidget(undoButton);
  controlsLayout->addWidget(redoButton);
  controlsLayout->addStretch();
  controlsLayout->addWidget(drawOneButton);
  controlsLayout->addWidget(drawThreeButton);

  connect(newGameButton, &QPushButton::clicked, this, [this]() { newGame(); });

  connect(undoButton, &QPushButton::clicked, this, [this]() { undoMove(); });

  connect(redoButton, &QPushButton::clicked, this, [this]() { redoMove(); });

  connect(drawOneButton, &QPushButton::clicked, this, [this]() {
    drawCount = 1;
    drawOneButton->setChecked(true);
    drawThreeButton->setChecked(false);
    refresh();
  });

  connect(drawThreeButton, &QPushButton::clicked, this, [this]() {
    drawCount = 3;
    drawThreeButton->setChecked(true);
    drawOneButton->setChecked(false);
    refresh();
  });

  // Stock, waste and foundations
  stockButton = new QPushButton(central);
  for (int i = 0; i < 2; ++i) {
    wastePreviewButtons[i] = new CardButton("", "", {}, central);
    wastePreviewButtons[i]->setAttribute(Qt::WA_TransparentForMouseEvents);
  }

  wasteButton = new CardButton(
      "", "waste",
      [this](const QString &source) { handleTableauDrop(source, -1); },
      central);

  connect(stockButton, &QPushButton::clicked, this,
          [this]() { stockClicked(); });

  connect(wasteButton, &QPushButton::clicked, this,
          [this]() { wasteClicked(); });

  for (int suit = 0; suit < 4; ++suit) {
    foundationButtons[suit] = new CardButton(
        "", "",
        [this, suit](const QString &source) {
          handleFoundationDrop(source, suit);
        },
        central);

    connect(foundationButtons[suit], &QPushButton::clicked, this,
            [this, suit]() { foundationClicked(suit); });
  }

  // Tableau
  tableauWidget = new QWidget(central);

  // Status
  statusLabel = new QLabel("Welcome to Klondike!", central);
  statusLabel->setStyleSheet(statusStyleSheet());

  // Host the game inside the CRT area of the terminal frame.
  frame = new TerminalFrame(this);

  QVBoxLayout *hostLayout = new QVBoxLayout(frame->contentHost());
  hostLayout->setContentsMargins(0, 0, 0, 0);
  hostLayout->addWidget(central);

  setCentralWidget(frame);
}

// --------------------------------------------------
// Layout and window size
// --------------------------------------------------

void MainWindow::showEvent(QShowEvent *event) {
  QMainWindow::showEvent(event);

  // The window frame is only known once the window exists.
  updateMinimumSize();

  if (!screenHooked && windowHandle()) {
    screenHooked = true;

    connect(windowHandle(), &QWindow::screenChanged, this,
            [this](QScreen *) { updateMinimumSize(); });
  }
}

void MainWindow::updateMinimumSize() {
  const QScreen *currentScreen = screen();

  if (!currentScreen) {
    currentScreen = QGuiApplication::primaryScreen();
  }

  if (!currentScreen) {
    return;
  }

  // The area a window can actually occupy: the screen without the taskbar and
  // without the window frame.
  const QSize available = currentScreen->availableGeometry().size();
  const QSize frameExtra = frameGeometry().size() - geometry().size();

  const BoardLayout::Size minimum = BoardLayout::minimumWindowSize(
      available.width() - frameExtra.width(),
      available.height() - frameExtra.height());

  setMinimumSize(minimum.width, minimum.height);

  if (LogLayoutMetrics) {
    qInfo().noquote() << QString("Minimum window size %1x%2 for a %3x%4 screen")
                             .arg(minimum.width)
                             .arg(minimum.height)
                             .arg(available.width())
                             .arg(available.height());
  }
}

void MainWindow::scheduleLayout() {
  // The first layout happens immediately so the window never shows an unsized
  // board. Later resizes are coalesced, so dragging a window edge does not
  // rebuild the whole table for every mouse movement.
  if (!layoutApplied) {
    applyLayout();
    return;
  }

  relayoutTimer->start();
}

void MainWindow::applyLayout() {
  if (!gameTable) {
    return;
  }

  const QSize size = gameTable->size();

  if (size.width() < 1 || size.height() < 1) {
    return;
  }

  QElapsedTimer timer;

  if (LogLayoutMetrics) {
    timer.start();
  }

  metrics = BoardLayout::computeMetrics(size.width(), size.height());

  const QString tableStyle = tableStyleSheet();

  if (tableStyle != appliedTableStyle) {
    gameTable->setStyleSheet(tableStyle);
    appliedTableStyle = tableStyle;
  }

  statusLabel->setStyleSheet(statusStyleSheet());

  // Toolbar
  controlsBar->setGeometry(metrics.boardLeft, metrics.controlsY,
                           metrics.boardWidth, metrics.controlsHeight);
  controlsLayout->setSpacing(metrics.controlSpacing);

  const QList<QPushButton *> controls =
      controlsBar->findChildren<QPushButton *>();

  for (QPushButton *control : controls) {
    control->setFixedHeight(metrics.controlsHeight);
  }

  // Stock and waste sit over the first two columns, the foundations over the
  // last four, as in classic Klondike.
  const QSize cardSize(metrics.cardWidth, metrics.cardHeight);

  const auto pileRect = [&](int column) {
    return QRect(QPoint(BoardLayout::columnX(metrics, column), metrics.pilesY),
                 cardSize);
  };

  stockButton->setGeometry(pileRect(0));
  const QRect wasteRect = pileRect(1);
  wasteButton->setGeometry(wasteRect);

  for (int suit = 0; suit < 4; ++suit) {
    foundationButtons[suit]->setGeometry(pileRect(3 + suit));
  }

  tableauWidget->setGeometry(metrics.boardLeft, metrics.tableauY,
                             metrics.boardWidth, metrics.tableauHeight);

  statusLabel->setGeometry(metrics.boardLeft, metrics.statusY,
                           metrics.boardWidth, metrics.statusHeight);

  refresh();

  layoutApplied = true;

  if (LogLayoutMetrics) {
    qInfo().noquote()
        << QString("Layout: content %1x%2, card %3x%4, tableau height %5, "
                   "relayout took %6 ms")
               .arg(size.width())
               .arg(size.height())
               .arg(metrics.cardWidth)
               .arg(metrics.cardHeight)
               .arg(metrics.tableauHeight)
               .arg(timer.elapsed());
  }
}

QString MainWindow::tableStyleSheet() const {
  return QString(R"(
        QWidget#gameTable {
            background-color: transparent;
            border: none;
        }

        QPushButton {
            background-color: #10271d;
            color: #a9c99b;
            border: 1px solid #526b48;
            border-radius: %1px;
            padding: %2px %3px;
            font-size: %4px;
        }

        QPushButton:hover {
            background-color: #1b3827;
            color: #d6e6b9;
            border-color: #8aa66c;
        }

        QPushButton:pressed {
            background-color: #07140f;
        }

        QPushButton:checked {
            background-color: #263c28;
            color: #e1c879;
            border: 1px solid #c2a65a;
        }

        QLabel {
            color: #b9d39e;
            font-size: %5px;
        }
    )")
      .arg(metrics.controlRadius)
      .arg(metrics.controlPaddingV)
      .arg(metrics.controlPaddingH)
      .arg(metrics.controlFontPx)
      .arg(metrics.statusFontPx);
}

QString MainWindow::statusStyleSheet() const {
  return QString("color: #c6d6a0;"
                 "font-size: %1px;"
                 "font-weight: bold;"
                 "padding: %2px;"
                 "background-color: rgba(5, 18, 12, 150);"
                 "border: 1px solid #354d35;"
                 "border-radius: 3px;")
      .arg(metrics.statusFontPx)
      .arg(metrics.statusPadding);
}

// --------------------------------------------------
// Card appearance
// --------------------------------------------------

QString MainWindow::cardText(const Card &card) const {
  if (!card.isFaceUp()) {
    return "◆";
  }

  QString rank;

  switch (static_cast<int>(card.getRank())) {
  case 1:
    rank = "A";
    break;
  case 11:
    rank = "J";
    break;
  case 12:
    rank = "Q";
    break;
  case 13:
    rank = "K";
    break;
  default:
    rank = QString::number(static_cast<int>(card.getRank()));
    break;
  }

  QString suit;

  switch (card.getSuit()) {
  case Suit::Hearts:
    suit = "♥";
    break;
  case Suit::Diamonds:
    suit = "♦";
    break;
  case Suit::Spades:
    suit = "♠";
    break;
  case Suit::Clubs:
    suit = "♣";
    break;
  }

  return rank + "\n" + suit;
}

QString MainWindow::cardStyle(const Card &card, bool selected) const {
  QString border =
      selected ? QString("%1px solid #f4d35e").arg(3 * metrics.borderPx)
               : QString("%1px solid #333333").arg(metrics.borderPx);

  const QString radius = QString::number(metrics.radiusPx);

  if (!card.isFaceUp()) {
    return "QPushButton {"
           "background-color: #183b2b;"
           "background-image: repeating-linear-gradient("
           "45deg, #183b2b, #183b2b 7px, #28533a 7px, #28533a 10px);"
           "color: white;"
           "border: " +
           border +
           ";"
           "border-radius: " +
           radius +
           "px;"
           "font-size: " +
           QString::number(metrics.backFontPx) +
           "px;"
           "font-weight: bold;"
           "padding: 0px;"
           "}";
  }

  QString color =
      (card.getSuit() == Suit::Hearts || card.getSuit() == Suit::Diamonds)
          ? "#c62828"
          : "#171717";

  return "QPushButton {"
         "background-color: #fffdf5;"
         "color: " +
         color +
         ";"
         "border: " +
         border +
         ";"
         "border-radius: " +
         radius +
         "px;"
         "font-size: " +
         QString::number(metrics.rankFontPx) +
         "px;"
         "font-weight: bold;"
         "padding: 0px;"
         "}";
}

// --------------------------------------------------
// Refresh interface
// --------------------------------------------------

void MainWindow::refresh() {
  // Stock
  if (board.getStockSize() > 0) {
    stockButton->setText("◆\n" + QString::number(board.getStockSize()));

    stockButton->setStyleSheet(QString("background-color: #183b2b;"
                                       "background-image: repeating-linear-gradient("
                                       "45deg, #183b2b, #183b2b 7px, #28533a 7px, #28533a 10px);"
                                       "color: #e1edcf;"
                                       "border: %1px solid #9dbb8b;"
                                       "border-radius: %2px;"
                                       "font-size: %3px;"
                                       "font-weight: bold;"
                                       "padding: 0px;")
                                   .arg(2 * metrics.borderPx)
                                   .arg(metrics.radiusPx)
                                   .arg(metrics.stockFontPx));
  } else {
    stockButton->setText("↻");

    stockButton->setStyleSheet(QString("background-color: #176b43;"
                                       "color: #d9f0df;"
                                       "border: %1px dashed #b5d5bf;"
                                       "border-radius: %2px;"
                                       "font-size: %3px;"
                                       "padding: 0px;")
                                   .arg(2 * metrics.borderPx)
                                   .arg(metrics.radiusPx)
                                   .arg(metrics.glyphFontPx));
  }

  // Waste. Recalculate the fan on every refresh: stock draws, undo/redo,
  // and switching Draw 1/Draw 3 can all change the visible stack without a resize.
  const QRect wasteRect(QPoint(BoardLayout::columnX(metrics, 1), metrics.pilesY),
                        QSize(metrics.cardWidth, metrics.cardHeight));
  const int wasteOffset = std::max(8, metrics.cardWidth / 4);
  const int wasteSize = board.getWasteSize();
  const int visible = wasteSize > 0 && drawCount == 3
                          ? std::min(3, wasteSize)
                          : (wasteSize > 0 ? 1 : 0);
  for (int i = 0; i < 2; ++i) {
    wastePreviewButtons[i]->setGeometry(
        wasteRect.translated(i * wasteOffset, 0));
    const int stackIndex = wasteSize - visible + i;
    if (i < visible - 1) {
      const Card &preview = board.getWasteCard(stackIndex);
      wastePreviewButtons[i]->setText(cardText(preview));
      wastePreviewButtons[i]->setStyleSheet(cardStyle(preview));
      wastePreviewButtons[i]->show();
      wastePreviewButtons[i]->raise();
    } else {
      wastePreviewButtons[i]->hide();
    }
  }

  if (wasteSize > 0) {
    wasteButton->setGeometry(
        wasteRect.translated((visible - 1) * wasteOffset, 0));
    Card *card = board.getWasteTop();
    wasteButton->setText(cardText(*card));
    wasteButton->setStyleSheet(cardStyle(*card, wasteSelected));
    wasteButton->show();
    wasteButton->raise();
  } else {
    wasteButton->setGeometry(wasteRect);
    wasteButton->setText("Waste");
    wasteButton->setStyleSheet(QString("background-color: #103d2b;"
                                       "color: #cce5d3;"
                                       "border: %1px dashed #8db99b;"
                                       "border-radius: %2px;"
                                       "font-size: %3px;"
                                       "padding: 0px;")
                                   .arg(2 * metrics.borderPx)
                                   .arg(metrics.radiusPx)
                                   .arg(metrics.labelFontPx));
  }

  // Foundations
  const QString suitNames[4] = {"♥", "♦", "♠", "♣"};

  for (int suit = 0; suit < 4; ++suit) {
    int count = board.getFoundationSize(suit);

    if (count > 0) {
      const Card &card = board.getFoundationCard(suit, count - 1);

      foundationButtons[suit]->setText(cardText(card));
      foundationButtons[suit]->setStyleSheet(cardStyle(card));
    } else {
      foundationButtons[suit]->setText(suitNames[suit]);

      QString color = suit < 2 ? "#ffb6b6" : "#e4eee7";

      foundationButtons[suit]->setStyleSheet(
          QString("background-color: #176b43;"
                  "color: %1;"
                  "border: %2px dashed #b5d5bf;"
                  "border-radius: %3px;"
                  "font-size: %4px;"
                  "padding: 0px;")
              .arg(color)
              .arg(2 * metrics.borderPx)
              .arg(metrics.radiusPx)
              .arg(metrics.glyphFontPx));
    }
  }

  refreshTableau();

  if (board.hasWon()) {
    statusLabel->setText("Congratulations! You won!");
  } else if (wasteSelected) {
    statusLabel->setText(
        "Waste selected — move it to a tableau pile or foundation.");
  } else if (selectedColumn >= 0) {
    statusLabel->setText(
        "Card selected — choose a destination or drag it there.");
  } else {
    statusLabel->setText(
        "Drag cards to move them, or click a card and its destination.");
  }
}

void MainWindow::refreshTableau() {
  // Remove old columns.
  const QList<QWidget *> oldColumns = tableauWidget->findChildren<QWidget *>(
      QString(), Qt::FindDirectChildrenOnly);

  for (QWidget *oldColumn : oldColumns) {
    delete oldColumn;
  }

  for (int column = 0; column < BoardLayout::ColumnCount; ++column) {
    int count = board.getTableauSize(column);

    // The face-down cards are the deepest ones (highest positions), drawn first
    // at the top of the column; the rest are face-up.
    int faceDown = 0;

    for (int position = 0; position < count; ++position) {
      if (!board.getTableauCard(column, position).isFaceUp()) {
        ++faceDown;
      }
    }

    const BoardLayout::Offsets offsets =
        BoardLayout::columnOffsets(metrics, faceDown, std::max(1, count - faceDown));

    int height = count == 0 ? metrics.cardHeight
                            : BoardLayout::cardTop(offsets, faceDown, count - 1) +
                                  metrics.cardHeight;

    QWidget *columnWidget = new QWidget(tableauWidget);
    columnWidget->setGeometry(column * metrics.columnPitch, 0,
                              metrics.cardWidth, height);

    if (count == 0) {
      DropArea *emptyArea = new DropArea(
          [this, column](const QString &source) {
            handleTableauDrop(source, column);
          },
          columnWidget);

      emptyArea->setGeometry(0, 0, metrics.cardWidth, metrics.cardHeight);

      emptyArea->setStyleSheet(QString("background-color: rgba(10, 55, 34, 0.35);"
                                       "border: %1px dashed #b5d5bf;"
                                       "border-radius: %2px;")
                                   .arg(2 * metrics.borderPx)
                                   .arg(metrics.radiusPx));

    } else {

      // Create cards from bottom to top so the exposed card
      // (position 0) is drawn last and remains visible.
      for (int position = count - 1; position >= 0; --position) {
        Card &card = board.getTableauCard(column, position);

        int y = BoardLayout::cardTop(offsets, faceDown, count - 1 - position);

        QString source;

        if (card.isFaceUp()) {
          source = "tableau|" + QString::number(column) + "|" +
                   QString::number(position);
        }

        CardButton *cardButton = new CardButton(
            cardText(card), source,
            [this, column](const QString &dragSource) {
              handleTableauDrop(dragSource, column);
            },
            columnWidget);

        cardButton->setGeometry(0, y, metrics.cardWidth, metrics.cardHeight);

        bool selected =
            selectedColumn == column && selectedPosition == position;

        cardButton->setStyleSheet(cardStyle(card, selected));

        connect(
            cardButton, &QPushButton::clicked, this,
            [this, column, position]() { tableauClicked(column, position); });
      }
    }

    // Columns are not managed by a layout, so they must be shown explicitly.
    columnWidget->show();
  }
}

// --------------------------------------------------
// Selection
// --------------------------------------------------

void MainWindow::clearSelection() {
  selectedColumn = -1;
  selectedPosition = -1;
  wasteSelected = false;
}

// --------------------------------------------------
// Game actions
// --------------------------------------------------

void MainWindow::stockClicked() {
  GameBoard previous = board;
  bool success = false;

  if (board.getStockSize() > 0) {
    success = board.drawFromStock(drawCount);
  } else {
    success = board.recycleWaste();
  }

  if (success) {
    history.record(previous);
    clearSelection();
    refresh();
  }
}

void MainWindow::wasteClicked() {
  if (board.getWasteSize() == 0) {
    return;
  }

  selectedColumn = -1;
  selectedPosition = -1;
  wasteSelected = !wasteSelected;

  refresh();
}

void MainWindow::tableauClicked(int column, int position) {
  if (wasteSelected) {
    GameBoard previous = board;

    if (board.moveWasteToTableau(column)) {
      history.record(previous);
      clearSelection();
    } else {
      statusLabel->setText("That move isn't legal.");
    }

    refresh();
    return;
  }

  if (selectedColumn >= 0) {
    if (selectedColumn == column) {
      clearSelection();
    } else {
      GameBoard previous = board;

      if (board.moveTableauSequence(selectedColumn, selectedPosition, column)) {

        history.record(previous);
        clearSelection();
      } else {
        statusLabel->setText("That move isn't legal.");

        if (position >= 0 &&
            board.getTableauCard(column, position).isFaceUp()) {
          selectedColumn = column;
          selectedPosition = position;
        }
      }
    }

    refresh();
    return;
  }

  if (position >= 0 && board.getTableauCard(column, position).isFaceUp()) {

    selectedColumn = column;
    selectedPosition = position;
    refresh();
  }
}

void MainWindow::foundationClicked(int suit) {
  GameBoard previous = board;
  bool success = false;

  if (wasteSelected) {
    Card *card = board.getWasteTop();

    if (card && static_cast<int>(card->getSuit()) == suit) {
      success = board.moveWasteToFoundation();
    }
  } else if (selectedColumn >= 0 && selectedPosition == 0) {
    Card &card = board.getTableauCard(selectedColumn, 0);

    if (static_cast<int>(card.getSuit()) == suit) {
      success = board.moveTableauToFoundation(selectedColumn);
    }
  }

  if (success) {
    history.record(previous);
    clearSelection();
    refresh();
  } else {
    statusLabel->setText("That foundation move isn't legal.");
  }
}

// --------------------------------------------------
// Drag-and-drop
// --------------------------------------------------

bool MainWindow::performDrop(const QString &source, int destination,
                             bool foundation) {

  GameBoard previous = board;
  bool success = false;

  QStringList parts = source.split('|');

  if (parts.isEmpty()) {
    return false;
  }

  if (parts[0] == "waste") {
    Card *card = board.getWasteTop();

    if (!card) {
      return false;
    }

    if (foundation) {
      if (static_cast<int>(card->getSuit()) == destination) {
        success = board.moveWasteToFoundation();
      }
    } else {
      success = board.moveWasteToTableau(destination);
    }

  } else if (parts[0] == "tableau" && parts.size() == 3) {
    bool colOk = false;
    bool posOk = false;

    int sourceColumn = parts[1].toInt(&colOk);
    int sourcePosition = parts[2].toInt(&posOk);

    if (!colOk || !posOk || sourceColumn < 0 || sourceColumn >= 7 ||
        sourcePosition < 0 ||
        sourcePosition >= board.getTableauSize(sourceColumn)) {
      return false;
    }

    if (foundation) {
      if (sourcePosition == 0) {
        Card &card = board.getTableauCard(sourceColumn, 0);

        if (static_cast<int>(card.getSuit()) == destination) {
          success = board.moveTableauToFoundation(sourceColumn);
        }
      }
    } else {
      success =
          board.moveTableauSequence(sourceColumn, sourcePosition, destination);
    }
  }

  if (success) {
    history.record(previous);
    clearSelection();
    refresh();
  } else {
    statusLabel->setText("That move isn't legal.");
  }

  return success;
}

void MainWindow::handleTableauDrop(const QString &source, int column) {

  if (column < 0 || column >= 7) {
    return;
  }

  performDrop(source, column, false);
}

void MainWindow::handleFoundationDrop(const QString &source, int suit) {

  if (suit < 0 || suit >= 4) {
    return;
  }

  performDrop(source, suit, true);
}

// --------------------------------------------------
// New game, undo and redo
// --------------------------------------------------

void MainWindow::newGame() {
  board.initialize();
  history.clear();
  clearSelection();
  refresh();
}

void MainWindow::undoMove() {
  if (history.undo(board)) {
    clearSelection();
    refresh();
  }
}

void MainWindow::redoMove() {
  if (history.redo(board)) {
    clearSelection();
    refresh();
  }
}
