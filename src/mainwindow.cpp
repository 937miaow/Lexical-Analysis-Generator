/**
 * @file mainwindow.cpp
 * @brief Qt MainWindow implementation for Task1 lexer generator.
 */

#include "mainwindow.h"

#include <QAbstractItemView>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QHeaderView>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextStream>

#include "ui_mainwindow.h"

namespace {
const int kAutomatonColumnCount = 4;
const int kTokenColumnCount = 6;
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent), ui_(new Ui::MainWindow) {
  ui_->setupUi(this);

  auto configureAutomatonTable = [](QTableWidget *table) {
    table->setColumnCount(kAutomatonColumnCount);
    table->setHorizontalHeaderLabels(
        {QObject::tr("状态"), QObject::tr("接受"), QObject::tr("规则"),
         QObject::tr("转移")});
    table->horizontalHeader()->setStretchLastSection(true);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
  };
  configureAutomatonTable(ui_->nfaTable);
  configureAutomatonTable(ui_->dfaTable);
  configureAutomatonTable(ui_->minDfaTable);

  ui_->tokenTable->setColumnCount(kTokenColumnCount);
  ui_->tokenTable->setHorizontalHeaderLabels(
      {tr("序号"), tr("编号"), tr("规则"), tr("词素"), tr("行"), tr("列")});
  ui_->tokenTable->horizontalHeader()->setStretchLastSection(true);
  ui_->tokenTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
  ui_->tokenTable->setSelectionBehavior(QAbstractItemView::SelectRows);
  ui_->tokenTable->setSelectionMode(QAbstractItemView::SingleSelection);

  connect(ui_->openRegexButton, &QPushButton::clicked, this,
          &MainWindow::OnOpenRegexFile);
  connect(ui_->saveRegexButton, &QPushButton::clicked, this,
          &MainWindow::OnSaveRegexFile);
  connect(ui_->tinyPresetButton, &QPushButton::clicked, this,
          &MainWindow::OnLoadTinyPreset);
  connect(ui_->runPipelineButton, &QPushButton::clicked, this,
          &MainWindow::OnRunPipeline);
  connect(ui_->exportCodeButton, &QPushButton::clicked, this,
          &MainWindow::OnExportGeneratedCode);
  connect(ui_->browseSampleButton, &QPushButton::clicked, this,
          &MainWindow::OnBrowseSampleFile);
  connect(ui_->browseOutputButton, &QPushButton::clicked, this,
          &MainWindow::OnBrowseOutputFile);
  connect(ui_->tokenizeButton, &QPushButton::clicked, this,
          &MainWindow::OnTokenizeSample);

  ui_->regexEditor->setPlainText(TinyPreset());
  AppendLog(tr("应用已启动，TINY 预设已载入。"));
}

MainWindow::~MainWindow() { delete ui_; }

void MainWindow::OnOpenRegexFile() {
  const QString path = QFileDialog::getOpenFileName(
      this, tr("选择正则定义"), current_regex_path_,
      tr("文本文件 (*.txt);;所有文件 (*.*)"));
  if (path.isEmpty()) {
    return;
  }
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    QMessageBox::warning(this, tr("打开失败"),
                         tr("无法读取文件: %1").arg(path));
    return;
  }
  const QString content = QString::fromUtf8(file.readAll());
  ui_->regexEditor->setPlainText(content);
  ui_->regexFilePathEdit->setText(path);
  current_regex_path_ = path;
  AppendLog(tr("已载入正则定义: %1").arg(path));
}

void MainWindow::OnSaveRegexFile() {
  QString path = current_regex_path_;
  if (path.isEmpty()) {
    path = QFileDialog::getSaveFileName(this, tr("保存正则定义"), path,
                                        tr("文本文件 (*.txt);;所有文件 (*.*)"));
  }
  if (path.isEmpty()) {
    return;
  }
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
    QMessageBox::warning(this, tr("保存失败"),
                         tr("无法写入文件: %1").arg(path));
    return;
  }
  QTextStream stream(&file);
  stream.setEncoding(QStringConverter::Utf8);
  stream << ui_->regexEditor->toPlainText();
  file.close();
  ui_->regexFilePathEdit->setText(path);
  current_regex_path_ = path;
  AppendLog(tr("正则定义已保存到: %1").arg(path));
}

void MainWindow::OnLoadTinyPreset() {
  ui_->regexEditor->setPlainText(TinyPreset());
  AppendLog(tr("已加载 TINY 规则模板"));
}

void MainWindow::OnRunPipeline() {
  const QString definitions = ui_->regexEditor->toPlainText();
  if (definitions.trimmed().isEmpty()) {
    QMessageBox::information(this, tr("缺少定义"), tr("请先输入正则定义。"));
    return;
  }
  std::string error;
  if (!pipeline_.Process(definitions.toStdString(), &error)) {
    QString message = tr("流水线执行失败。");
    if (!error.empty()) {
      message += "\n" + QString::fromStdString(error);
    }
    QMessageBox::critical(this, tr("流水线错误"), message);
    AppendLog(message);
    return;
  }
  last_pipeline_source_ = definitions;
  DisplayArtifacts();
  AppendLog(tr("流水线执行完成。"));
}

void MainWindow::OnExportGeneratedCode() {
  if (!EnsurePipelineReady()) {
    return;
  }
  QString path = current_code_path_;
  if (path.isEmpty()) {
    path = QFileDialog::getSaveFileName(this, tr("导出代码"), path,
                                        tr("C++ 源文件 (*.cpp);;所有文件 (*.*)"));
  }
  if (path.isEmpty()) {
    return;
  }
  QFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
    QMessageBox::warning(this, tr("导出失败"),
                         tr("无法写入文件: %1").arg(path));
    return;
  }
  QTextStream stream(&file);
  stream.setEncoding(QStringConverter::Utf8);
  stream << QString::fromStdString(pipeline_.artifacts().generated_code);
  file.close();
  ui_->codeFilePathEdit->setText(path);
  current_code_path_ = path;
  AppendLog(tr("代码已导出到: %1").arg(path));
}

void MainWindow::OnBrowseSampleFile() {
  const QString path = QFileDialog::getOpenFileName(
      this, tr("选择源程序"), sample_source_path_,
      tr("源程序 (*.tny *.mc);;所有文件 (*.*)"));
  if (path.isEmpty()) {
    return;
  }
  sample_source_path_ = path;
  ui_->sampleFilePathEdit->setText(path);
  AppendLog(tr("已选择源程序: %1").arg(path));
}

void MainWindow::OnBrowseOutputFile() {
  const QString path = QFileDialog::getSaveFileName(
      this, tr("选择输出文件"), token_output_path_,
      tr("文本文件 (*.lex *.txt);;所有文件 (*.*)"));
  if (path.isEmpty()) {
    return;
  }
  token_output_path_ = path;
  ui_->outputFilePathEdit->setText(path);
  AppendLog(tr("已选择输出文件: %1").arg(path));
}

void MainWindow::OnTokenizeSample() {
  if (!EnsurePipelineReady()) {
    return;
  }
  if (sample_source_path_.isEmpty()) {
    OnBrowseSampleFile();
    if (sample_source_path_.isEmpty()) {
      return;
    }
  }
  QFile file(sample_source_path_);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    QMessageBox::warning(this, tr("读取失败"),
                         tr("无法打开源程序: %1").arg(sample_source_path_));
    return;
  }
  const QString content = QString::fromUtf8(file.readAll());
  std::string error;
  const std::vector<task1::TokenInstance> tokens =
      pipeline_.Tokenize(content.toStdString(), &error);
  if (!error.empty()) {
    QMessageBox::critical(this, tr("词法分析失败"),
                          QString::fromStdString(error));
    AppendLog(QString::fromStdString(error));
    return;
  }
  UpdateTokenTable(tokens);
  AppendLog(tr("词法分析完成，共 %1 个 token。").arg(tokens.size()));

  if (!token_output_path_.isEmpty()) {
    QFile output(token_output_path_);
    if (output.open(QIODevice::WriteOnly | QIODevice::Text)) {
      QTextStream stream(&output);
      stream.setEncoding(QStringConverter::Utf8);
      for (const auto &token : tokens) {
        stream << token.index << '\t' << token.code << '\t'
               << QString::fromStdString(token.rule_name) << '\t'
               << QString::fromStdString(token.lexeme) << '\t' << token.line
               << '\t' << token.column << '\n';
      }
      output.close();
    } else {
      QMessageBox::warning(this, tr("写入失败"),
                           tr("无法写入输出文件: %1").arg(token_output_path_));
    }
  }
}

void MainWindow::UpdateAutomatonTable(
    const std::vector<task1::AutomatonDisplayRow> &rows, QTableWidget *table) {
  table->setRowCount(static_cast<int>(rows.size()));
  for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
    const auto &row = rows[i];
    table->setItem(i, 0, new QTableWidgetItem(QString::number(row.state_id)));
    table->setItem(i, 1, new QTableWidgetItem(row.accepting ? tr("是") : tr("否")));
    table->setItem(i, 2,
                   new QTableWidgetItem(QString::fromStdString(row.token_name)));
    table->setItem(i, 3, new QTableWidgetItem(
                              QString::fromStdString(row.transition_summary)));
  }
  table->resizeColumnsToContents();
  table->horizontalHeader()->setStretchLastSection(true);
}

void MainWindow::UpdateTokenTable(
    const std::vector<task1::TokenInstance> &tokens) {
  ui_->tokenTable->setRowCount(static_cast<int>(tokens.size()));
  for (int i = 0; i < static_cast<int>(tokens.size()); ++i) {
    const auto &token = tokens[i];
    ui_->tokenTable->setItem(i, 0,
                             new QTableWidgetItem(QString::number(token.index)));
    ui_->tokenTable->setItem(i, 1,
                             new QTableWidgetItem(QString::number(token.code)));
    ui_->tokenTable->setItem(
        i, 2, new QTableWidgetItem(QString::fromStdString(token.rule_name)));
    ui_->tokenTable->setItem(
        i, 3, new QTableWidgetItem(QString::fromStdString(token.lexeme)));
    ui_->tokenTable->setItem(i, 4,
                             new QTableWidgetItem(QString::number(token.line)));
    ui_->tokenTable->setItem(
        i, 5, new QTableWidgetItem(QString::number(token.column)));
  }
  ui_->tokenTable->resizeColumnsToContents();
  ui_->tokenTable->horizontalHeader()->setStretchLastSection(true);
}

void MainWindow::AppendLog(const QString &message) {
  const QString timestamp =
      QDateTime::currentDateTime().toString("[yyyy-MM-dd hh:mm:ss]");
  ui_->logConsole->appendPlainText(timestamp + " " + message);
}

bool MainWindow::EnsurePipelineReady() {
  if (!pipeline_.has_result()) {
    QMessageBox::information(this, tr("需要执行流水线"),
                             tr("请先运行流水线。"));
    return false;
  }
  if (last_pipeline_source_ != ui_->regexEditor->toPlainText()) {
    QMessageBox::information(this, tr("正则已修改"),
                             tr("正则内容发生改变，请重新运行流水线。"));
    return false;
  }
  return true;
}

void MainWindow::DisplayArtifacts() {
  const auto &artifacts = pipeline_.artifacts();
  UpdateAutomatonTable(artifacts.nfa_rows, ui_->nfaTable);
  UpdateAutomatonTable(artifacts.dfa_rows, ui_->dfaTable);
  UpdateAutomatonTable(artifacts.min_dfa_rows, ui_->minDfaTable);
  ui_->codePreview->setPlainText(
      QString::fromStdString(artifacts.generated_code));
}

QString MainWindow::TinyPreset() {
  return QStringLiteral(
      "# TINY lexical rules\n"
      "_IF100=[Ii][Ff]\n"
      "_THEN101=[Tt][Hh][Ee][Nn]\n"
      "_ELSE102=[Ee][Ll][Ss][Ee]\n"
      "_END103=[Ee][Nn][Dd]\n"
      "_REPEAT104=[Rr][Ee][Pp][Ee][Aa][Tt]\n"
      "_UNTIL105=[Uu][Nn][Tt][Ii][Ll]\n"
      "_READ106=[Rr][Ee][Aa][Dd]\n"
      "_WRITE107=[Ww][Rr][Ii][Tt][Ee]\n"
      "_ASSIGN120=:=\n"
      "_EQ121==\n"
      "_LT122=<\n"
      "_GT123=>\n"
      "_LE124=<=\n"
      "_GE125=>=\n"
      "_NE126=<>\n"
      "_PLUS130=\\+\n"
      "_MINUS131=-\n"
      "_MULT132=\\*\n"
      "_DIV133=/\n"
      "_MOD134=%\n"
      "_POW135=\\^\n"
      "_LBRACE140={\n"
      "_RBRACE141=}\n"
      "_SEMI142=;\n"
      "_LPAREN143=\\(\n"
      "_RPAREN144=\\)\n"
      "_ID200=[A-Za-z][A-Za-z0-9]*\n"
      "_NUM201=[0-9]+\n"
      "_COMMENT0={[^}]*}\n"
      "_WS0=[ \\t\\r\\n]+\n");
}
