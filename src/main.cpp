/**
 * @copyright (c) 2025 GitHub Copilot
 * @file main.cpp
 * @brief Task1 词法分析生成器 GUI 应用入口。
 * @version 1.0.0
 * @author GitHub Copilot
 * @date 2025-11-30
 * @history 1.0.0 课程实验 Task1 首次版本。
 */

#include "mainwindow.h"

#include <QApplication>

int main(int argc, char *argv[]) {
  QApplication app(argc, argv);
  MainWindow window;
  window.show();
  return app.exec();
}
