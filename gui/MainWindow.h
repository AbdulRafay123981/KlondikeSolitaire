#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QString>

#include "GameBoard.h"
#include "GameHistory.h"

class QLabel;
class QPushButton;
class QWidget;
class QGridLayout;
class TerminalFrame;

class MainWindow : public QMainWindow {
public:
  explicit MainWindow(QWidget *parent = nullptr);

private:
  GameBoard board;
  GameHistory history;

  QPushButton *stockButton = nullptr;
  QPushButton *wasteButton = nullptr;
  QPushButton *foundationButtons[4]{};

  QPushButton *drawOneButton = nullptr;
  QPushButton *drawThreeButton = nullptr;

  QWidget *tableauWidget = nullptr;
  QGridLayout *tableauLayout = nullptr;
  QLabel *statusLabel = nullptr;
  TerminalFrame *frame = nullptr;

  int drawCount = 1;
  int selectedColumn = -1;
  int selectedPosition = -1;
  bool wasteSelected = false;

  void buildInterface();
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
