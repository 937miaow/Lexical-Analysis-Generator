# Task1 词法分析生成器

Task1 是一个使用 Qt 6 + C++20 编写的桌面应用，用于完成词法分析生成器的全部流水线：

```text
正则表达式 -> NFA -> DFA -> 最小化 DFA -> 词法分析源程序 -> 单词编码输出
```

图形界面支持加载/编辑命名正则表达式、以状态表形式展示各阶段自动机、预览自动生成的词法分析器源码，并在界面内直接对示例程序（如 TINY）进行词法分析验证。

## 目录结构

```text
Task1/
├─ CMakeLists.txt          # Qt6 / C++20 构建脚本
├─ include/                # 头文件（mainwindow、regex pipeline）
├─ src/                    # 源代码（Qt 逻辑 + 自动机算法）
└─ build/                  # 建议的 out-of-source 构建目录
```

## 环境要求

- CMake ≥ 3.21
- Qt 6（Widgets 模块）以及支持 C++20 的编译器
- Windows 上推荐使用 Qt 自带的 MSVC/MinGW 工具链，并在配置时设置 `CMAKE_PREFIX_PATH` 指向 Qt 安装目录

## 构建步骤

```bash
# 在项目根目录执行
cmake -S . -B build -DCMAKE_PREFIX_PATH="<Qt6路径>"
cmake --build build
```

生成的可执行文件位于 `build/Task1.exe`（不同平台文件名不同）。如需部署，可使用 CMake install 目标或 `windeployqt` 等工具拷贝依赖库。

## GUI 功能与按钮说明

### Regex Definitions 分组

| 按钮/控件 | 功能说明 | 使用步骤 |
|-----------|----------|----------|
| **Open...** | 选择并加载包含 `name=regex` 行的正则定义文件，填充到下方编辑器 | 点击按钮 → 选择文件 → 点击“打开” |
| **Save** | 将当前编辑器内容保存到原文件（若尚未保存，会提示选择路径） | 修改正则后点击保存 |
| **Load TINY Preset** | 将内置的 TINY 语言正则模板填入编辑器，方便直接测试 | 点击即可覆盖当前文本 |
| **Run Pipeline** | 执行“正则→NFA→DFA→最小化DFA→代码生成”全流程，并刷新所有展示视图 | 输入/加载正则 → 点击该按钮 → 观察下方各个 Tab 的结果 |
| **Export Code...** | 将自动生成的 C++ 词法分析器源码保存到指定路径，默认文件名 `GeneratedLexer.cpp` | 先运行 Pipeline → 点击此按钮 → 选择导出位置 |

### Sample Tokenization 分组

| 按钮/控件 | 功能说明 | 使用步骤 |
|-----------|----------|----------|
| **Source Program** 输入框 + **Browse...** | 选择待测试的源程序（如 `sample.tny`） | 点击 Browse → 选中文件 |
| **Token Output** 输入框 + **Browse...** | 指定 token 输出文件（可选，UI 仍会显示结果） | 点击 Browse → 设定输出路径 |
| **Tokenize Source** | 使用最新的最小化 DFA 对所选源文件做词法分析，结果显示在 Tokens 标签页，并写入输出文件（若已设置） | 确保 Pipeline 已运行且源文件/输出文件路径正确 → 点击按钮 |

### Tabs 区域

- **NFA Table / DFA Table / Min DFA Table**：展示各阶段状态转移表（状态编号、是否接受、匹配 token 名称、转移摘要）。
- **Generated Code**：显示自动生成的 switch-case 词法分析器源码（对应任务要求中的“生成方法二”）。
- **Tokens**：展示最近一次“Tokenize Source”的结果（序号、编码、规则名、词素、行列号）。
- **Logs**：记录所有操作日志及错误信息，便于追踪流程。

## 推荐使用流程

1. 启动 `Task1` 可执行文件。
2. 在 Regex Definitions 区域加载或编写正则定义（可先点击 **Load TINY Preset** 进行验证）。
3. 点击 **Run Pipeline**，在 Tabs 中确认 NFA/DFA/Min DFA 及生成代码是否符合预期。
4. 需要导出源码时点击 **Export Code...**，得到 `GeneratedLexer.cpp`。
5. 在 Sample Tokenization 区域选择 `sample.tny`（或任意待测文件），可选填 token 输出文件路径。
6. 点击 **Tokenize Source**，查看 Tokens 表与日志。如需测试 TINY 官方流程，可将结果保存为 `sample.lex`。
7. 若修改了正则，请再次执行 **Run Pipeline**，否则会提示自动机已过期。

## 正则定义约定

- 语法：`规则名+可选数字 = 正则表达式`（例：`_ID200=[A-Za-z][A-Za-z0-9]*`）。
- 规则名中包含 `_` 的视为需要输出 token 的规则；不含 `_` 或手动设置编码为 0 表示仅用于匹配（如空白、注释）。
- 支持的操作符：`|`（并）、隐式连接、`*`（闭包）、`+`（正闭包）、`?`（可选）、`()`（分组）、`[]`（字符集与范围）、`\` 转义（`\n`、`\t`、转义特殊符号等）。
- 系统按出现顺序确定优先级，先定义的规则在同优先级冲突时胜出。

## 导出源码后在命令行测试

1. 在 GUI 中执行 **Run Pipeline → Export Code...**，得到 `GeneratedLexer.cpp`。
2. 在命令行编译并运行：

```bash
<your-compiler> -std=c++17 GeneratedLexer.cpp -o TinyLexer
./TinyLexer sample.tny sample.lex
```

3. 检查 `sample.lex`（制表符分隔：序号、编码、规则名、词素、行、列），应与 GUI Tokens 标签显示一致。

## 常见问题

- **Pipeline Error**：多为正则语法错误或缺少 `=`，弹窗与日志会提示具体位置。
- **Tokenization Error**：源文件存在无法匹配的字符，会给出行/列号；检查是否缺少相应规则。
- **未及时重新运行 Pipeline**：当编辑器内容与缓存不一致时，系统会提示需重新执行。
- **部署到其他机器**：使用 `windeployqt`（Windows）或 Qt Creator 的部署功能复制所需 DLL/框架。

## 可扩展方向

- 在 GUI 中集成导出后自动编译/运行的流程。
- 增加自动机构图可视化，而不仅是表格。
- 正则编辑器支持语法高亮、自动补全等。

如遇问题，请先查看 Logs 标签的详细记录，再对照正则定义逐步排查。祝使用愉快！
