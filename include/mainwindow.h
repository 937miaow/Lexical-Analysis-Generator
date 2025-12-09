/**
 * @copyright (c) 2025 GitHub Copilot
 * @file mainwindow.h
 * @brief 词法分析生成器主窗口声明，负责连接所有界面交互与后端流水线。
 * @version 1.0.0
 * @author GitHub Copilot
 * @date 2025-11-30
 * @history 1.0.0 初始版本。
 */

#ifndef TASK1_INCLUDE_MAINWINDOW_H_
#define TASK1_INCLUDE_MAINWINDOW_H_

#include <QMainWindow>
#include <QString>

#include <vector>

#include "core/regex_pipeline.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class QTableWidget;

/**
 * @brief 应用程序主窗口，负责将用户操作与正则处理流水线串联。
 */
class MainWindow : public QMainWindow {
  Q_OBJECT

 public:
  /**
   * @brief 创建主窗口并完成信号槽绑定。
   * @param parent Qt 传入的父窗口指针，可为 nullptr。
   */
  explicit MainWindow(QWidget *parent = nullptr);

  /**
   * @brief 释放 UI 资源。
   */
  ~MainWindow() override;

 private slots:
  /**
   * @brief 打开正则定义文件并载入编辑器。
   */
  void OnOpenRegexFile();

  /**
   * @brief 保存当前编辑器中的正则定义。
   */
  void OnSaveRegexFile();

  /**
   * @brief 载入内置 TINY 语言规则模板。
   */
  void OnLoadTinyPreset();

  /**
   * @brief 执行“正则 → 自动机 → 代码”流水线并刷新视图。
   */
  void OnRunPipeline();

  /**
   * @brief 将生成的词法分析源码导出到指定文件。
   */
  void OnExportGeneratedCode();

  /**
   * @brief 选择待分析的源程序文件。
   */
  void OnBrowseSampleFile();

  /**
   * @brief 选择保存 token 输出的文件。
   */
  void OnBrowseOutputFile();

  /**
   * @brief 使用最小化 DFA 对源程序进行词法分析。
   */
  void OnTokenizeSample();

 private:
  /**
   * @brief 使用自动机摘要数据填充表格。
   * @param rows 自动机状态摘要列表。
   * @param table 目标 QTableWidget。
   */
  void UpdateAutomatonTable(const std::vector<task1::AutomatonDisplayRow> &rows,
                            QTableWidget *table);

  /**
   * @brief 用 token 化结果刷新 token 表格。
   * @param tokens 词法分析输出序列。
   */
  void UpdateTokenTable(const std::vector<task1::TokenInstance> &tokens);

  /**
   * @brief 追加带时间戳的日志信息。
   * @param message 需要写入的文本。
   */
  void AppendLog(const QString &message);

  /**
   * @brief 确认流水线结果是否与当前正则一致。
   * @return 若可安全使用流水线产物返回 true，否则返回 false。
   */
  bool EnsurePipelineReady();

  /**
   * @brief 将最新流水线产物同步到界面。
   */
  void DisplayArtifacts();

  /**
   * @brief 获取内置 TINY 语言正则模板。
   * @return 多行字符串形式的正则定义。
   */
  static QString TinyPreset();

  /** @brief UI 自动生成类实例。 */
  Ui::MainWindow *ui_;

  /** @brief 正则处理流水线核心对象。 */
  task1::RegexPipeline pipeline_;

  /** @brief 最近一次打开/保存的正则文件路径。 */
  QString current_regex_path_;

  /** @brief 最近一次导出的词法分析器源码路径。 */
  QString current_code_path_;

  /** @brief 待分析的源程序路径。 */
  QString sample_source_path_;

  /** @brief token 输出文件路径。 */
  QString token_output_path_;
  
  /** @brief 最近一次成功执行流水线时的正则文本快照。 */
  QString last_pipeline_source_;
};

#endif  // TASK1_INCLUDE_MAINWINDOW_H_
