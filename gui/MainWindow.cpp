#include "MainWindow.h"

#include "TerminalFrame.h"

#include <QApplication>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFont>
#include <QFrame>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMimeData>
#include <QMouseEvent>
#include <QPalette>
#include <QPushButton>
#include <QScreen>
#include <QStyleHints>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <functional>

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

protected:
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
// Main window
// --------------------------------------------------

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {

  board.initialize();

  buildInterface();
  refresh();

  setWindowTitle("Klondike Solitaire");

  // Provisional window sizing for the terminal frame (GUI milestone 1). The
  // artwork is letterboxed to any window shape, so only a sensible default and
  // a floor are needed. The final minimum size is decided together with the
  // scalable layout in milestone 2.
  QSize initialSize(1600, 900);
  if (const QScreen *screen = QGuiApplication::primaryScreen()) {
    const QSize available = screen->availableGeometry().size();
    const double fit =
        std::min({1.0, 0.92 * available.width() / initialSize.width(),
                  0.92 * available.height() / initialSize.height()});
    initialSize = QSize(qRound(initialSize.width() * fit),
                        qRound(initialSize.height() * fit));
  }
  resize(initialSize);
  setMinimumSize(960, 540);
}

void MainWindow::buildInterface() {
  QWidget *central = new QWidget(this);
  central->setObjectName("gameTable");

  central->setStyleSheet(R"(
        QWidget#gameTable {
            background-color: #176b43;
        }

        QPushButton {
            background-color: #e8e8e8;
            color: #222222;
            border: 1px solid #a4b5a9;
            border-radius: 5px;
            padding: 7px 14px;
            font-size: 13px;
        }

        QPushButton:hover {
            background-color: #ffffff;
        }

        QPushButton:checked {
            background-color: #d6eadc;
            border: 2px solid #f4d35e;
        }

        QLabel {
            color: #ffffff;
            font-size: 14px;
        }
    )");

  QVBoxLayout *mainLayout = new QVBoxLayout(central);
  mainLayout->setContentsMargins(22, 18, 22, 18);
  mainLayout->setSpacing(22);

  // Toolbar
  QHBoxLayout *controls = new QHBoxLayout();

  QPushButton *newGameButton = new QPushButton("New Game");
  QPushButton *undoButton = new QPushButton("Undo");
  QPushButton *redoButton = new QPushButton("Redo");

  drawOneButton = new QPushButton("Draw 1");
  drawThreeButton = new QPushButton("Draw 3");

  drawOneButton->setCheckable(true);
  drawThreeButton->setCheckable(true);
  drawOneButton->setChecked(true);

  controls->addWidget(newGameButton);
  controls->addWidget(undoButton);
  controls->addWidget(redoButton);
  controls->addStretch();
  controls->addWidget(drawOneButton);
  controls->addWidget(drawThreeButton);

  mainLayout->addLayout(controls);

  connect(newGameButton, &QPushButton::clicked, this, [this]() { newGame(); });

  connect(undoButton, &QPushButton::clicked, this, [this]() { undoMove(); });

  connect(redoButton, &QPushButton::clicked, this, [this]() { redoMove(); });

  connect(drawOneButton, &QPushButton::clicked, this, [this]() {
    drawCount = 1;
    drawOneButton->setChecked(true);
    drawThreeButton->setChecked(false);
  });

  connect(drawThreeButton, &QPushButton::clicked, this, [this]() {
    drawCount = 3;
    drawThreeButton->setChecked(true);
    drawOneButton->setChecked(false);
  });

  // Stock, waste and foundations
  QHBoxLayout *piles = new QHBoxLayout();
  piles->setSpacing(12);

  stockButton = new QPushButton();
  wasteButton = new CardButton("", "waste", [this](const QString &source) {
    handleTableauDrop(source, -1);
  });

  stockButton->setFixedSize(88, 124);
  wasteButton->setFixedSize(88, 124);

  piles->addWidget(stockButton);
  piles->addWidget(wasteButton);

  piles->addStretch();

  connect(stockButton, &QPushButton::clicked, this,
          [this]() { stockClicked(); });

  connect(wasteButton, &QPushButton::clicked, this,
          [this]() { wasteClicked(); });

  for (int suit = 0; suit < 4; ++suit) {
    foundationButtons[suit] =
        new CardButton("", "", [this, suit](const QString &source) {
          handleFoundationDrop(source, suit);
        });

    foundationButtons[suit]->setFixedSize(88, 124);
    piles->addWidget(foundationButtons[suit]);

    connect(foundationButtons[suit], &QPushButton::clicked, this,
            [this, suit]() { foundationClicked(suit); });
  }

  mainLayout->addLayout(piles);

  // Tableau
  tableauWidget = new QWidget();
  tableauLayout = new QGridLayout(tableauWidget);

  tableauLayout->setAlignment(Qt::AlignTop | Qt::AlignLeft);
  tableauLayout->setHorizontalSpacing(15);
  tableauLayout->setVerticalSpacing(0);
  tableauLayout->setContentsMargins(0, 0, 0, 0);

  mainLayout->addWidget(tableauWidget);
  mainLayout->addStretch();

  // Status
  statusLabel = new QLabel("Welcome to Klondike!");
  statusLabel->setStyleSheet("color: #e5f3e9;"
                             "font-size: 14px;"
                             "font-weight: bold;"
                             "padding: 6px;");

  mainLayout->addWidget(statusLabel);

  // Host the game inside the CRT area of the terminal frame. The game keeps
  // its existing fixed-pixel layout, so it is clipped by the screen area until
  // the scalable layout of milestone 2.
  frame = new TerminalFrame(this);

  QVBoxLayout *hostLayout = new QVBoxLayout(frame->contentHost());
  hostLayout->setContentsMargins(0, 0, 0, 0);
  hostLayout->addWidget(central);

  setCentralWidget(frame);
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
  QString border = selected ? "3px solid #f4d35e" : "1px solid #333333";

  if (!card.isFaceUp()) {
    return "QPushButton {"
           "background-color: #244f91;"
           "background-image: repeating-linear-gradient("
           "45deg, #244f91, #244f91 7px, #315f9f 7px, #315f9f 10px);"
           "color: white;"
           "border: " +
           border +
           ";"
           "border-radius: 9px;"
           "font-size: 35px;"
           "font-weight: bold;"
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
         "border-radius: 9px;"
         "font-size: 25px;"
         "font-weight: bold;"
         "}";
}

// --------------------------------------------------
// Refresh interface
// --------------------------------------------------

void MainWindow::refresh() {
  // Stock
  if (board.getStockSize() > 0) {
    stockButton->setText("◆\n" + QString::number(board.getStockSize()));

    stockButton->setStyleSheet("background-color: #244f91;"
                               "color: white;"
                               "border: 2px solid #dce8f8;"
                               "border-radius: 9px;"
                               "font-size: 23px;"
                               "font-weight: bold;");
  } else {
    stockButton->setText("↻");

    stockButton->setStyleSheet("background-color: #176b43;"
                               "color: #d9f0df;"
                               "border: 2px dashed #b5d5bf;"
                               "border-radius: 9px;"
                               "font-size: 30px;");
  }

  // Waste
  if (board.getWasteSize() > 0) {
    Card *card = board.getWasteTop();

    wasteButton->setText(cardText(*card));
    wasteButton->setStyleSheet(cardStyle(*card, wasteSelected));
  } else {
    wasteButton->setText("Waste");
    wasteButton->setStyleSheet("background-color: #176b43;"
                               "color: #cce5d3;"
                               "border: 2px dashed #b5d5bf;"
                               "border-radius: 9px;"
                               "font-size: 15px;");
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

      foundationButtons[suit]->setStyleSheet("background-color: #176b43;"
                                             "color: " +
                                             color +
                                             ";"
                                             "border: 2px dashed #b5d5bf;"
                                             "border-radius: 9px;"
                                             "font-size: 30px;");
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
  while (QLayoutItem *item = tableauLayout->takeAt(0)) {
    if (QWidget *widget = item->widget()) {
      delete widget;
    }

    delete item;
  }

  for (int column = 0; column < 7; ++column) {
    int count = board.getTableauSize(column);

    QWidget *columnWidget = new QWidget(tableauWidget);
    columnWidget->setFixedWidth(90);

    int height = count == 0 ? 126 : 126 + (count - 1) * 30;

    columnWidget->setFixedHeight(height);

    if (count == 0) {
      DropArea *emptyArea = new DropArea(
          [this, column](const QString &source) {
            handleTableauDrop(source, column);
          },
          columnWidget);

      emptyArea->setGeometry(0, 0, 88, 124);

      emptyArea->setStyleSheet("background-color: rgba(10, 55, 34, 0.35);"
                               "border: 2px dashed #b5d5bf;"
                               "border-radius: 9px;");

    } else {

      // Create cards from bottom to top so the exposed card
      // (position 0) is drawn last and remains visible.
      for (int position = count - 1; position >= 0; --position) {
        Card &card = board.getTableauCard(column, position);

        int y = (count - 1 - position) * 30;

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

        cardButton->setGeometry(0, y, 88, 124);

        bool selected =
            selectedColumn == column && selectedPosition == position;

        cardButton->setStyleSheet(cardStyle(card, selected));

        connect(
            cardButton, &QPushButton::clicked, this,
            [this, column, position]() { tableauClicked(column, position); });
      }
    }

    tableauLayout->addWidget(columnWidget, 0, column);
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
