/**
 * @copyright (c) 2025 GitHub Copilot
 * @file regex_pipeline.h
 * @brief 正则处理流水线头文件，定义自动机构造与代码生成接口。
 * @version 1.0.0
 * @author GitHub Copilot
 * @date 2025-11-30
 * @history 1.0.0 初始版本。
 */

#ifndef TASK1_INCLUDE_CORE_REGEX_PIPELINE_H_
#define TASK1_INCLUDE_CORE_REGEX_PIPELINE_H_

#include <array>
#include <limits>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace task1 {

/** @brief DFA/最小化 DFA 所使用的 ASCII 上限。 */
inline constexpr int kAsciiLimit = 128;

/**
 * @brief 描述一条命名正则规则。
 */
struct RuleDefinition {
  std::string name;       /** 规则名称。 */
  std::string regex;      /** 正则表达式原文。 */
  bool requires_code = true; /** 是否需要在 token 表中输出。 */
  int token_code = 0;     /** 该 token 对应的编码。 */
  std::size_t priority = 0; /** 定义出现次序，用于冲突消解。 */
};

/**
 * @brief 自动机状态在界面中的显示摘要。
 */
struct AutomatonDisplayRow {
  int state_id = 0;                     /** 状态编号。 */
  bool accepting = false;                /** 是否为接受态。 */
  std::string token_name;               /** 命中的 token 名称。 */
  std::string transition_summary;       /** 归纳后的转移概览。 */
};

/**
 * @brief 最小化 DFA 输出的单个 token 信息。
 */
struct TokenInstance {
  std::size_t index = 0;       /** 在序列中的序号。 */
  int code = -1;               /** token 编码。 */
  std::string rule_name;       /** 触发的规则名称。 */
  std::string lexeme;          /** 匹配到的词素。 */
  std::size_t line = 1;        /** 起始行号。 */
  std::size_t column = 1;      /** 起始列号。 */
};

/**
 * @brief 前端展示所需的全部中间产物。
 */
struct PipelineArtifacts {
  std::vector<AutomatonDisplayRow> nfa_rows;     /** NFA 状态表。 */
  std::vector<AutomatonDisplayRow> dfa_rows;     /** DFA 状态表。 */
  std::vector<AutomatonDisplayRow> min_dfa_rows; /** 最小化 DFA 状态表。 */
  std::string generated_code;                   /** 自动生成的 C++ 代码。 */
};

/**
 * @brief 执行“正则→NFA→DFA→最小化 DFA→代码”流水线并缓存结果。
 */
class RegexPipeline {
 public:
  /** @brief 构造空流水线实例。 */
  RegexPipeline();

  /**
   * @brief 解析正则定义、生成自动机并产出源码。
   * @param definitions name=regex 形式的多行文本。
   * @param error_message 若失败用于写入错误信息，可为 nullptr。
   * @return 当所有阶段成功时返回 true。
   */
  bool Process(const std::string &definitions, std::string *error_message);

  /**
   * @brief 判断流水线是否已有可用产物。
   * @return 若可直接取用产物则返回 true。
   */
  [[nodiscard]] bool has_result() const;

  /**
   * @brief 获取缓存的最新产物。
   * @return 产物常量引用。
   */
  [[nodiscard]] const PipelineArtifacts &artifacts() const;

  /**
   * @brief 使用最小化 DFA 对源程序进行词法分析。
   * @param source 源文件完整内容。
   * @param error_message 若分析失败写入错误描述，可为 nullptr。
   * @return 成功时返回 token 序列；失败返回空向量。
   */
  std::vector<TokenInstance> Tokenize(const std::string &source,
                                      std::string *error_message) const;

 private:
  struct RegexToken;
  struct NfaState;
  struct DfaState;
  struct MinState;

  /**
   * @brief 解析 name=regex 定义。
   * @param definitions 文本内容。
   * @param error_message 错误输出指针。
   * @return 解析成功返回 true。
   */
  bool ParseDefinitions(const std::string &definitions,
                        std::string *error_message);
  /** @brief 构建 NFA。 */
  bool BuildNfa(std::string *error_message);

  /** @brief 子集法构建 DFA。 */
  bool BuildDfa(std::string *error_message);

  /** @brief Hopcroft 手法最小化 DFA。 */
  bool MinimizeDfa(std::string *error_message);

  /** @brief 依据最小化 DFA 生成 switch-case 代码。 */
  bool GenerateSource(std::string *error_message);

  /** @brief 构造 NFA 状态的文字描述。 */
  std::string BuildStateTransitionSummary(const NfaState &state) const;

  /** @brief 构造 DFA 状态的文字描述。 */
  std::string BuildStateTransitionSummary(const DfaState &state) const;

  /** @brief 构造最小化 DFA 状态的文字描述。 */
  std::string BuildStateTransitionSummary(const MinState &state) const;

  /** @brief 将正则表达式拆分为词法 token。 */
  std::vector<RegexToken> TokenizeRegex(const std::string &expression,
                                        std::string *error_message) const;

  /** @brief 自动插入显式连接符。 */
  std::vector<RegexToken> InsertConcatTokens(
      const std::vector<RegexToken> &tokens) const;
      
  /** @brief 将中缀表达式转换为后缀表达式。 */
  std::vector<RegexToken> ToPostfix(const std::vector<RegexToken> &tokens,
                                    std::string *error_message) const;

  /** @brief 复位所有内部缓存。 */
  void Reset();

  struct KeywordEntry {
    int code = -1;
    std::string name;
  };

  bool IsKeywordRegex(const std::string &regex, std::string *lexeme_lower) const;

  std::vector<RuleDefinition> rules_;  /** 解析后的规则列表。 */
  std::unordered_map<std::string, KeywordEntry> keyword_map_; /** 关键字重写表，key 为小写词素。 */
  int id_token_code_ = -1;              /** ID 规则的 token 编码，用于重写关键字。 */
  std::vector<NfaState> nfa_states_;   /** NFA 状态集合。 */
  std::vector<DfaState> dfa_states_;   /** DFA 状态集合。 */
  std::vector<MinState> min_states_;   /** 最小化 DFA 状态集合。 */
  std::vector<char> alphabet_;         /** 参与转换的字符集合。 */
  std::set<char> alphabet_lookup_;     /** 去重后的字符辅助集合。 */
  int nfa_start_state_ = -1;           /** NFA 起始状态编号。 */
  int dfa_start_state_ = -1;           /** DFA 起始状态编号。 */
  int min_start_state_ = -1;           /** 最小化 DFA 起始状态编号。 */
  PipelineArtifacts artifacts_;        /** 缓存的界面展示数据。 */
  bool has_result_ = false;            /** 标记是否已成功执行流水线。 */
};

}  // namespace task1

// ===== Internal struct definitions =========================================

/**
 * @brief 表示正则表达式拆分后的单个 token。
 */
struct task1::RegexPipeline::RegexToken {
  enum class Type {
    kLiteral,   /** 普通字符。 */
    kUnion,     /** 竖线并集。 */
    kConcat,    /** 隐式连接。 */
    kStar,      /** Kleene 星。 */
    kPlus,      /** 至少一次。 */
    kQuestion,  /** 可选项。 */
    kLParen,    /** 左括号。 */
    kRParen,    /** 右括号。 */
    kCharClass  /** 字符类。 */
  };
  Type type = Type::kLiteral;            /** token 类型。 */
  std::vector<char> characters;          /** 关联字符集合。 */
};

/**
 * @brief Thompson 构造得到的 NFA 状态。
 */
struct task1::RegexPipeline::NfaState {
  int id = -1;                                /** 状态编号。 */
  std::map<char, std::set<int>> transitions;  /** 字符转移表。 */
  std::set<int> epsilon;                      /** ε 转移集合。 */
  bool accepting = false;                     /** 是否接受态。 */
  int token_code = -1;                        /** 匹配 token 编码。 */
  std::string token_name;                     /** 匹配规则名称。 */
  std::size_t priority =
      std::numeric_limits<std::size_t>::max(); /** 规则优先级。 */
};

/**
 * @brief 子集法生成的 DFA 状态。
 */
struct task1::RegexPipeline::DfaState {
  int id = -1;                          /** 状态编号。 */
  std::set<int> nfa_states;             /** 对应的 NFA 状态集合。 */
  std::map<char, int> transitions;      /** 字符映射到目标状态。 */
  bool accepting = false;               /** 是否接受态。 */
  int token_code = -1;                  /** 匹配 token 编码。 */
  std::string token_name;               /** 匹配规则名称。 */
  std::size_t priority =
      std::numeric_limits<std::size_t>::max(); /** 规则优先级。 */
};

/**
 * @brief Hopcroft 最小化后的 DFA 状态描述。
 */
struct task1::RegexPipeline::MinState {
  int id = -1;                          /** 状态编号。 */
  bool accepting = false;               /** 是否接受态。 */
  int token_code = -1;                  /** 匹配 token 编码。 */
  std::string token_name;               /** 匹配规则名称。 */
  std::size_t priority =
      std::numeric_limits<std::size_t>::max(); /** 规则优先级。 */
  std::array<int, kAsciiLimit> transitions{};  /** ASCII 转移表。 */

  MinState() { transitions.fill(-1); }
};

#endif  // TASK1_INCLUDE_CORE_REGEX_PIPELINE_H_
