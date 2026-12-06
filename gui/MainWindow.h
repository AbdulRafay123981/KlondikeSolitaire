#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QString>

#include "BoardLayout.h"
#include "GameBoard.h"
#include "GameHistory.h"

class QHBoxLayout;
class QLabel;
class QPushButton;
class QShowEvent;
class QTimer;
class QWidget;
class TerminalFrame;

class MainWindow : public QMainWindow {
public:
  explicit MainWindow(QWidget *parent = nullptr);

protected:
  void showEvent(QShowEvent *event) override;

private:
  GameBoard board;
  GameHistory history;

  QPushButton *stockButton = nullptr;
  QPushButton *wasteButton = nullptr;
  QPushButton *wastePreviewButtons[2]{};
  QPushButton *foundationButtons[4]{};

  QPushButton *drawOneButton = nullptr;
  QPushButton *drawThreeButton = nullptr;

  QWidget *gameTable = nullptr;
  QWidget *controlsBar = nullptr;
  QHBoxLayout *controlsLayout = nullptr;
  QWidget *tableauWidget = nullptr;
  QLabel *statusLabel = nullptr;
  TerminalFrame *frame = nullptr;

  QTimer *relayoutTimer = nullptr;
  BoardLayout::Metrics metrics;
  QString appliedTableStyle;
  bool layoutApplied = false;
  bool screenHooked = false;

  int drawCount = 1;
  int selectedColumn = -1;
  int selectedPosition = -1;
  bool wasteSelected = false;

  void buildInterface();
  void scheduleLayout();
  void applyLayout();
  void updateMinimumSize();
  QString tableStyleSheet() const;
  QString statusStyleSheet() const;
  void refresh();
  void refreshTableau();

  void stockClicked();
  void wasteClicked();
  void tableauClicked(int column, int position);
  void foundationClicked(int suit);

  void newGame();
  void undoMove();
  void redoMove();

  void handleTableauDrop(const QString &source, int column);
  void handleFoundationDrop(const QString &source, int suit);
  bool performDrop(const QString &source, int destination, bool foundation);

  QString cardText(const Card &card) const;
  QString cardStyle(const Card &card, bool selected = false) const;

  void clearSelection();
};

#endif
