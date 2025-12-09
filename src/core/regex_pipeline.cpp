/**
 * @file regex_pipeline.cpp
 * @brief Regex pipeline implementation for Task1.
 */

#include "core/regex_pipeline.h"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <stack>
#include <utility>

namespace task1 {
namespace {

std::string Trim(const std::string &text) {
  const std::size_t begin = text.find_first_not_of(" \t\r\n");
  if (begin == std::string::npos) {
    return "";
  }
  const std::size_t end = text.find_last_not_of(" \t\r\n");
  return text.substr(begin, end - begin + 1);
}

std::string PrettyChar(char ch) {
  switch (ch) {
    case '\n':
      return "\\n";
    case '\r':
      return "\\r";
    case '\t':
      return "\\t";
    case '\\':
      return "\\\\";
    case '\'':
      return "\\'";
    default:
      if (std::isprint(static_cast<unsigned char>(ch)) != 0) {
        return std::string(1, ch);
      }
      std::ostringstream oss;
      oss << "0x" << std::hex << static_cast<int>(static_cast<unsigned char>(ch));
      return oss.str();
  }
}

std::string DescribeChars(const std::vector<char> &chars) {
  if (chars.empty()) {
    return "";
  }
  std::vector<char> sorted = chars;
  std::sort(sorted.begin(), sorted.end());
  sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());
  std::ostringstream oss;
  bool first = true;
  for (std::size_t i = 0; i < sorted.size();) {
    std::size_t j = i;
    while (j + 1 < sorted.size() &&
           static_cast<unsigned char>(sorted[j + 1]) ==
               static_cast<unsigned char>(sorted[j]) + 1) {
      ++j;
    }
    if (!first) {
      oss << ",";
    }
    first = false;
    if (i == j) {
      oss << "'" << PrettyChar(sorted[i]) << "'";
    } else {
      oss << "['" << PrettyChar(sorted[i]) << "'-'" << PrettyChar(sorted[j])
          << "']";
    }
    i = j + 1;
  }
  return oss.str();
}

void AppendSummary(std::ostringstream &oss, bool &first, const std::string &text) {
  if (!first) {
    oss << ", ";
  }
  oss << text;
  first = false;
}

std::string FormatStateSet(const std::set<int> &states) {
  if (states.empty()) {
    return "{}";
  }
  std::ostringstream oss;
  oss << "{";
  bool first = true;
  for (int value : states) {
    if (!first) {
      oss << ",";
    }
    oss << value;
    first = false;
  }
  oss << "}";
  return oss.str();
}

}  // namespace

RegexPipeline::RegexPipeline() = default;

bool RegexPipeline::has_result() const { return has_result_; }

const PipelineArtifacts &RegexPipeline::artifacts() const { return artifacts_; }

void RegexPipeline::Reset() {
  rules_.clear();
  keyword_map_.clear();
  id_token_code_ = -1;
  nfa_states_.clear();
  dfa_states_.clear();
  min_states_.clear();
  alphabet_.clear();
  alphabet_lookup_.clear();
  nfa_start_state_ = -1;
  dfa_start_state_ = -1;
  min_start_state_ = -1;
  artifacts_ = PipelineArtifacts{};
  has_result_ = false;
}

bool RegexPipeline::Process(const std::string &definitions,
                            std::string *error_message) {
  Reset();
  if (!ParseDefinitions(definitions, error_message)) {
    return false;
  }
  if (!BuildNfa(error_message)) {
    return false;
  }
  if (!BuildDfa(error_message)) {
    return false;
  }
  if (!MinimizeDfa(error_message)) {
    return false;
  }
  if (!GenerateSource(error_message)) {
    return false;
  }
  has_result_ = true;
  return true;
}

std::vector<TokenInstance> RegexPipeline::Tokenize(
    const std::string &source, std::string *error_message) const {
  if (!has_result_ || min_start_state_ < 0 || min_states_.empty()) {
    if (error_message != nullptr) {
      *error_message = "Pipeline has not been executed.";
    }
    return {};
  }
  if (error_message != nullptr) {
    error_message->clear();
  }
  std::vector<TokenInstance> tokens;
  std::size_t cursor = 0;
  std::size_t line = 1;
  std::size_t column = 1;
  const std::size_t length = source.size();
  while (cursor < length) {
    int state = min_start_state_;
    int last_accept = -1;
    std::size_t last_cursor = cursor;
    std::size_t last_line = line;
    std::size_t last_column = column;
    std::size_t scan_cursor = cursor;
    std::size_t scan_line = line;
    std::size_t scan_column = column;
    while (scan_cursor < length) {
      unsigned char symbol = static_cast<unsigned char>(source[scan_cursor]);
      if (symbol >= kAsciiLimit) {
        break;
      }
      int next = min_states_.at(state).transitions.at(symbol);
      if (next == -1) {
        break;
      }
      char consumed = source[scan_cursor];
      ++scan_cursor;
      if (consumed == '\n' || consumed == '\r') {
        ++scan_line;
        scan_column = 1;
      } else {
        ++scan_column;
      }
      state = next;
      if (min_states_.at(state).accepting) {
        last_accept = state;
        last_cursor = scan_cursor;
        last_line = scan_line;
        last_column = scan_column;
      }
    }
    if (last_accept == -1) {
      if (error_message != nullptr) {
        std::ostringstream oss;
        oss << "Lexical error near line " << line << ", column " << column;
        *error_message = oss.str();
      }
      return {};
    }
    if (last_cursor == cursor) {
      if (error_message != nullptr) {
        *error_message = "Zero-length token matched. Please refine regex rules.";
      }
      return {};
    }
    const std::size_t consumed = last_cursor - cursor;
    const std::string lexeme = source.substr(cursor, consumed);
    const MinState &accept_state = min_states_.at(last_accept);
    if (accept_state.token_code > 0) {
      TokenInstance token;
      token.index = tokens.size() + 1;
      token.code = accept_state.token_code;
      token.rule_name = accept_state.token_name;
      token.lexeme = lexeme;
      token.line = line;
      token.column = column;

      if (id_token_code_ >= 0 && token.code == id_token_code_) {
        std::string lowered = token.lexeme;
        for (char &ch : lowered) {
          ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        auto it = keyword_map_.find(lowered);
        if (it != keyword_map_.end()) {
          token.code = it->second.code;
          token.rule_name = it->second.name;
        }
      }

      tokens.push_back(token);
    }
    cursor = last_cursor;
    line = last_line;
    column = last_column;
  }
  return tokens;
}

bool RegexPipeline::ParseDefinitions(const std::string &definitions,
                                     std::string *error_message) {
  std::istringstream stream(definitions);
  std::string line;
  std::size_t order = 0;
  int auto_code = 1000;
  while (std::getline(stream, line)) {
    std::string trimmed = Trim(line);
    if (trimmed.empty() || trimmed[0] == '#') {
      continue;
    }
    const std::size_t eq = trimmed.find('=');
    if (eq == std::string::npos) {
      if (error_message != nullptr) {
        *error_message = "Missing '=' in definition: " + trimmed;
      }
      return false;
    }
    std::string name = Trim(trimmed.substr(0, eq));
    std::string regex = Trim(trimmed.substr(eq + 1));
    if (name.empty() || regex.empty()) {
      if (error_message != nullptr) {
        *error_message = "Invalid definition: " + trimmed;
      }
      return false;
    }
    int code = -1;
    std::size_t pos = name.size();
    while (pos > 0 && std::isdigit(static_cast<unsigned char>(name[pos - 1])) != 0) {
      --pos;
    }
    if (pos < name.size()) {
      code = std::stoi(name.substr(pos));
      name = name.substr(0, pos);
    } else {
      code = auto_code++;
    }
    RuleDefinition rule;
    rule.name = name;
    rule.regex = regex;
    rule.requires_code = name.find('_') != std::string::npos;
    rule.token_code = code;
    rule.priority = order++;
    std::string keyword_lexeme;
    if (IsKeywordRegex(regex, &keyword_lexeme)) {
      keyword_map_[keyword_lexeme] = KeywordEntry{code, rule.name};
      continue;
    }
    if (rule.name == "ID" || rule.name == "_ID") {
      id_token_code_ = rule.token_code;
    }
    rules_.push_back(rule);
  }
  if (rules_.empty()) {
    if (error_message != nullptr) {
      *error_message = "No regex definitions were provided.";
    }
  }
  return !rules_.empty();
}

bool RegexPipeline::BuildNfa(std::string *error_message) {
  struct Fragment { int start = -1; int accept = -1; };
  nfa_states_.clear();
  alphabet_lookup_.clear();
  auto new_state = [this]() {
    NfaState state;
    state.id = static_cast<int>(nfa_states_.size());
    nfa_states_.push_back(state);
    return state.id;
  };
  nfa_start_state_ = new_state();

  for (const RuleDefinition &rule : rules_) {
    std::string local_error;
    std::vector<RegexToken> tokens = TokenizeRegex(rule.regex, &local_error);
    if (!local_error.empty()) {
      if (error_message != nullptr) {
        *error_message = "Regex error in " + rule.name + ": " + local_error;
      }
      return false;
    }
    tokens = InsertConcatTokens(tokens);
    std::vector<RegexToken> postfix = ToPostfix(tokens, &local_error);
    if (!local_error.empty()) {
      if (error_message != nullptr) {
        *error_message = "Regex error in " + rule.name + ": " + local_error;
      }
      return false;
    }
    std::stack<Fragment> stack;
    for (const RegexToken &token : postfix) {
      switch (token.type) {
        case RegexToken::Type::kLiteral: {
          const int start = new_state();
          const int accept = new_state();
          nfa_states_[start].transitions[token.characters.front()].insert(accept);
          alphabet_lookup_.insert(token.characters.front());
          stack.push({start, accept});
          break;
        }
        case RegexToken::Type::kCharClass: {
          const int start = new_state();
          const int accept = new_state();
          for (char ch : token.characters) {
            nfa_states_[start].transitions[ch].insert(accept);
            alphabet_lookup_.insert(ch);
          }
          stack.push({start, accept});
          break;
        }
        case RegexToken::Type::kConcat: {
          if (stack.size() < 2) {
            local_error = "Malformed concatenation.";
            break;
          }
          Fragment right = stack.top();
          stack.pop();
          Fragment left = stack.top();
          stack.pop();
          nfa_states_[left.accept].epsilon.insert(right.start);
          stack.push({left.start, right.accept});
          break;
        }
        case RegexToken::Type::kUnion: {
          if (stack.size() < 2) {
            local_error = "Malformed union.";
            break;
          }
          Fragment right = stack.top();
          stack.pop();
          Fragment left = stack.top();
          stack.pop();
          const int start = new_state();
          const int accept = new_state();
          nfa_states_[start].epsilon.insert(left.start);
          nfa_states_[start].epsilon.insert(right.start);
          nfa_states_[left.accept].epsilon.insert(accept);
          nfa_states_[right.accept].epsilon.insert(accept);
          stack.push({start, accept});
          break;
        }
        case RegexToken::Type::kStar: {
          if (stack.empty()) {
            local_error = "Unattached * operator.";
            break;
          }
          Fragment frag = stack.top();
          stack.pop();
          const int start = new_state();
          const int accept = new_state();
          nfa_states_[start].epsilon.insert(frag.start);
          nfa_states_[start].epsilon.insert(accept);
          nfa_states_[frag.accept].epsilon.insert(frag.start);
          nfa_states_[frag.accept].epsilon.insert(accept);
          stack.push({start, accept});
          break;
        }
        case RegexToken::Type::kPlus: {
          if (stack.empty()) {
            local_error = "Unattached + operator.";
            break;
          }
          Fragment frag = stack.top();
          stack.pop();
          const int start = new_state();
          const int accept = new_state();
          nfa_states_[start].epsilon.insert(frag.start);
          nfa_states_[frag.accept].epsilon.insert(frag.start);
          nfa_states_[frag.accept].epsilon.insert(accept);
          stack.push({start, accept});
          break;
        }
        case RegexToken::Type::kQuestion: {
          if (stack.empty()) {
            local_error = "Unattached ? operator.";
            break;
          }
          Fragment frag = stack.top();
          stack.pop();
          const int start = new_state();
          const int accept = new_state();
          nfa_states_[start].epsilon.insert(frag.start);
          nfa_states_[start].epsilon.insert(accept);
          nfa_states_[frag.accept].epsilon.insert(accept);
          stack.push({start, accept});
          break;
        }
        case RegexToken::Type::kLParen:
        case RegexToken::Type::kRParen:
          break;
      }
      if (!local_error.empty()) {
        break;
      }
    }
    if (!local_error.empty()) {
      if (error_message != nullptr) {
        *error_message = local_error;
      }
      return false;
    }
    if (stack.size() != 1) {
      if (error_message != nullptr) {
        *error_message = "Malformed regex for rule " + rule.name;
      }
      return false;
    }
    Fragment fragment = stack.top();
    nfa_states_[nfa_start_state_].epsilon.insert(fragment.start);
    NfaState &accept_state = nfa_states_[fragment.accept];
    accept_state.accepting = true;
    accept_state.token_code = rule.token_code;
    accept_state.token_name = rule.name;
    accept_state.priority = rule.priority;
  }

  std::set<char> dedup;
  for (const NfaState &state : nfa_states_) {
    for (const auto &entry : state.transitions) {
      dedup.insert(entry.first);
    }
  }
  alphabet_lookup_.swap(dedup);
  alphabet_.assign(alphabet_lookup_.begin(), alphabet_lookup_.end());
  if (alphabet_.empty()) {
    alphabet_.push_back(' ');
    alphabet_lookup_.insert(' ');
  }

  artifacts_.nfa_rows.clear();
  for (const NfaState &state : nfa_states_) {
    AutomatonDisplayRow row;
    row.state_id = state.id;
    row.accepting = state.accepting;
    row.token_name = state.token_name;
    row.transition_summary = BuildStateTransitionSummary(state);
    artifacts_.nfa_rows.push_back(row);
  }
  return true;
}

bool RegexPipeline::BuildDfa(std::string *error_message) {
  if (nfa_states_.empty()) {
    if (error_message != nullptr) {
      *error_message = "NFA is empty.";
    }
    return false;
  }
  dfa_states_.clear();

  auto epsilon_closure = [this](const std::set<int> &states) {
    std::set<int> closure = states;
    std::stack<int> stack;
    for (int state : states) {
      stack.push(state);
    }
    while (!stack.empty()) {
      int state = stack.top();
      stack.pop();
      for (int target : nfa_states_[state].epsilon) {
        if (closure.insert(target).second) {
          stack.push(target);
        }
      }
    }
    return closure;
  };

  auto move = [this](const std::set<int> &states, char symbol) {
    std::set<int> result;
    for (int state : states) {
      const auto it = nfa_states_[state].transitions.find(symbol);
      if (it != nfa_states_[state].transitions.end()) {
        result.insert(it->second.begin(), it->second.end());
      }
    }
    return result;
  };

  std::map<std::set<int>, int> state_ids;
  std::queue<int> pending;

  std::set<int> start_set = epsilon_closure({nfa_start_state_});
  DfaState start_state;
  start_state.id = 0;
  start_state.nfa_states = start_set;
  state_ids[start_set] = 0;
  dfa_states_.push_back(start_state);
  pending.push(0);
  dfa_start_state_ = 0;

  auto adopt_accept = [](DfaState &dfa_state, const std::vector<NfaState> &nfa_states) {
    for (int id : dfa_state.nfa_states) {
      const NfaState &state = nfa_states[id];
      if (!state.accepting) {
        continue;
      }
      if (!dfa_state.accepting || state.priority < dfa_state.priority ||
          (state.priority == dfa_state.priority &&
           state.token_code < dfa_state.token_code)) {
        dfa_state.accepting = true;
        dfa_state.priority = state.priority;
        dfa_state.token_code = state.token_code;
        dfa_state.token_name = state.token_name;
      }
    }
  };

  adopt_accept(dfa_states_.front(), nfa_states_);

  while (!pending.empty()) {
    const int current_id = pending.front();
    pending.pop();
    DfaState &current = dfa_states_[current_id];
    for (char symbol : alphabet_) {
      std::set<int> next = epsilon_closure(move(current.nfa_states, symbol));
      if (next.empty()) {
        continue;
      }
      int target_id;
      auto it = state_ids.find(next);
      if (it == state_ids.end()) {
        target_id = static_cast<int>(dfa_states_.size());
        DfaState new_state;
        new_state.id = target_id;
        new_state.nfa_states = next;
        adopt_accept(new_state, nfa_states_);
        dfa_states_.push_back(new_state);
        state_ids[next] = target_id;
        pending.push(target_id);
      } else {
        target_id = it->second;
      }
      current.transitions[symbol] = target_id;
    }
  }

  artifacts_.dfa_rows.clear();
  for (const DfaState &state : dfa_states_) {
    AutomatonDisplayRow row;
    row.state_id = state.id;
    row.accepting = state.accepting;
    row.token_name = state.token_name;
    row.transition_summary = BuildStateTransitionSummary(state);
    artifacts_.dfa_rows.push_back(row);
  }
  return true;
}

bool RegexPipeline::MinimizeDfa(std::string *error_message) {
  if (dfa_states_.empty()) {
    if (error_message != nullptr) {
      *error_message = "DFA is empty.";
    }
    return false;
  }
  using AcceptKey = std::pair<int, std::string>;
  std::map<AcceptKey, std::set<int>> accepting_groups;
  std::set<int> rejecting;
  for (const DfaState &state : dfa_states_) {
    if (state.accepting) {
      AcceptKey key{state.token_code, state.token_name};
      accepting_groups[key].insert(state.id);
    } else {
      rejecting.insert(state.id);
    }
  }
  std::vector<std::set<int>> partitions;
  for (auto &entry : accepting_groups) {
    partitions.push_back(entry.second);
  }
  if (!rejecting.empty()) {
    partitions.push_back(rejecting);
  }
  if (partitions.empty()) {
    partitions.push_back({0});
  }

  std::queue<int> work;
  for (int i = 0; i < static_cast<int>(partitions.size()); ++i) {
    work.push(i);
  }

  std::vector<int> partition_id(dfa_states_.size(), -1);
  for (std::size_t idx = 0; idx < partitions.size(); ++idx) {
    for (int state : partitions[idx]) {
      partition_id[state] = static_cast<int>(idx);
    }
  }

  auto preimage = [this](const std::set<int> &targets, char symbol) {
    std::set<int> result;
    for (const DfaState &state : dfa_states_) {
      auto it = state.transitions.find(symbol);
      if (it != state.transitions.end() && targets.count(it->second) > 0) {
        result.insert(state.id);
      }
    }
    return result;
  };

  while (!work.empty()) {
    int current_part = work.front();
    work.pop();
    const std::set<int> splitter = partitions[current_part];
    for (char symbol : alphabet_) {
      const std::set<int> reach = preimage(splitter, symbol);
      if (reach.empty()) {
        continue;
      }
      for (std::size_t idx = 0; idx < partitions.size(); ++idx) {
        std::set<int> &part = partitions[idx];
        std::set<int> inter;
        std::set<int> diff;
        for (int state : part) {
          if (reach.count(state) > 0) {
            inter.insert(state);
          } else {
            diff.insert(state);
          }
        }
        if (inter.empty() || diff.empty()) {
          continue;
        }
        part = inter;
        partitions.push_back(diff);
        const int new_id = static_cast<int>(partitions.size() - 1);
        for (int state : partitions[new_id]) {
          partition_id[state] = new_id;
        }
        for (int state : partitions[idx]) {
          partition_id[state] = static_cast<int>(idx);
        }
        work.push(static_cast<int>(idx));
        work.push(new_id);
      }
    }
  }

  min_states_.clear();
  min_states_.reserve(partitions.size());
  for (const std::set<int> &part : partitions) {
    if (part.empty()) {
      continue;
    }
    MinState state;
    state.id = static_cast<int>(min_states_.size());
    const int representative = *part.begin();
    for (int member : part) {
      const DfaState &dfa_state = dfa_states_.at(member);
      if (!dfa_state.accepting) {
        continue;
      }
      if (!state.accepting || dfa_state.priority < state.priority ||
          (dfa_state.priority == state.priority &&
           dfa_state.token_code < state.token_code)) {
        state.accepting = true;
        state.priority = dfa_state.priority;
        state.token_code = dfa_state.token_code;
        state.token_name = dfa_state.token_name;
      }
    }
    for (int symbol = 0; symbol < kAsciiLimit; ++symbol) {
      const auto it = dfa_states_[representative].transitions.find(
          static_cast<char>(symbol));
      if (it == dfa_states_[representative].transitions.end()) {
        state.transitions[symbol] = -1;
      } else {
        state.transitions[symbol] = partition_id[it->second];
      }
    }
    if (part.count(dfa_start_state_) > 0) {
      min_start_state_ = state.id;
    }
    min_states_.push_back(state);
  }

  if (min_start_state_ < 0 && !min_states_.empty()) {
    min_start_state_ = 0;
  }

  artifacts_.min_dfa_rows.clear();
  for (const MinState &state : min_states_) {
    AutomatonDisplayRow row;
    row.state_id = state.id;
    row.accepting = state.accepting;
    row.token_name = state.token_name;
    row.transition_summary = BuildStateTransitionSummary(state);
    artifacts_.min_dfa_rows.push_back(row);
  }
  return true;
}

bool RegexPipeline::GenerateSource(std::string *error_message) {
  if (min_states_.empty()) {
    if (error_message != nullptr) {
      *error_message = "Minimized DFA is empty.";
    }
    return false;
  }
  std::ostringstream oss;
  oss << "#include <cstddef>\n";
  oss << "#include <cstdint>\n";
  oss << "#include <cctype>\n";
  oss << "#include <fstream>\n";
  oss << "#include <sstream>\n";
  oss << "#include <iostream>\n";
  oss << "#include <stdexcept>\n";
  oss << "#include <string>\n";
  oss << "#include <utility>\n\n";

  oss << "namespace generated {\n\n";
  oss << "struct Token {\n";
  oss << "  int code;\n";
  oss << "  std::string lexeme;\n";
  oss << "  std::string rule;\n";
  oss << "  std::size_t line;\n";
  oss << "  std::size_t column;\n";
  oss << "};\n\n";

  oss << "class Lexer {\n";
  oss << " public:\n";
  oss << "  explicit Lexer(std::string input) : input_(std::move(input)) {}\n";
  oss << "  Token NextToken();\n";
  oss << " private:\n";
  oss << "  static bool IsAccepting(int state);\n";
  oss << "  static int AcceptCode(int state);\n";
  oss << "  static const char* AcceptRule(int state);\n";
  oss << "  static int NextState(int state, unsigned char ch);\n";
  oss << "  void Advance(char ch);\n";
  oss << "  std::string input_;\n";
  oss << "  std::size_t cursor_ = 0;\n";
  oss << "  std::size_t line_ = 1;\n";
  oss << "  std::size_t column_ = 1;\n";
  oss << "};\n\n";

  oss << "namespace {\n";
  oss << "constexpr int kStateCount = " << min_states_.size() << ";\n";
  oss << "constexpr int kStartState = " << min_start_state_ << ";\n";
  oss << "constexpr int kIdCode = " << id_token_code_ << ";\n";
  oss << "const bool kAccept[kStateCount] = {";
  for (std::size_t idx = 0; idx < min_states_.size(); ++idx) {
    oss << (min_states_[idx].accepting ? "true" : "false");
    if (idx + 1 < min_states_.size()) {
      oss << ", ";
    }
  }
  oss << "};\n";
  oss << "const int kCodes[kStateCount] = {";
  for (std::size_t idx = 0; idx < min_states_.size(); ++idx) {
    oss << min_states_[idx].token_code;
    if (idx + 1 < min_states_.size()) {
      oss << ", ";
    }
  }
  oss << "};\n";
  oss << "const char* kRules[kStateCount] = {";
  for (std::size_t idx = 0; idx < min_states_.size(); ++idx) {
    oss << '"' << min_states_[idx].token_name << '"';
    if (idx + 1 < min_states_.size()) {
      oss << ", ";
    }
  }
  oss << "};\n";
  if (!keyword_map_.empty() && id_token_code_ >= 0) {
    oss << "struct KeywordEntry { const char* lexeme; int code; const char* rule; };\n";
    oss << "constexpr KeywordEntry kKeywords[] = {";
    bool first_kw = true;
    for (const auto &entry : keyword_map_) {
      if (!first_kw) {
        oss << ", ";
      }
      first_kw = false;
      oss << '{' << '"' << entry.first << '"' << ", " << entry.second.code
          << ", " << '"' << entry.second.name << '"' << '}';
    }
    oss << "};\n";
  }
  oss << "}  // namespace\n\n";

  oss << "void Lexer::Advance(char ch) {\n";
  oss << "  ++cursor_;\n";
  oss << "  if (ch == '\\n' || ch == '\\r') {\n";
  oss << "    ++line_;\n";
  oss << "    column_ = 1;\n";
  oss << "  } else {\n";
  oss << "    ++column_;\n";
  oss << "  }\n";
  oss << "}\n\n";

  oss << "int Lexer::NextState(int state, unsigned char ch) {\n";
  oss << "  if (state < 0 || state >= kStateCount) {\n";
  oss << "    return -1;\n";
  oss << "  }\n";
  oss << "  switch (state) {\n";

  auto char_literal = [](unsigned char value) {
    switch (value) {
      case '\n':
        return std::string("'\\n'");
      case '\r':
        return std::string("'\\r'");
      case '\t':
        return std::string("'\\t'");
      case '\\':
        return std::string("'\\\\'");
      default:
        break;
    }
    if (value == '\'') {
      return std::string("'\\''");
    }
    if (std::isprint(static_cast<unsigned char>(value)) != 0) {
      return std::string("'") + static_cast<char>(value) + "'";
    }
    std::ostringstream literal;
    literal << "'\\x" << std::uppercase << std::hex << std::setw(2) << std::setfill('0')
            << static_cast<int>(value) << "'";
    return literal.str();
  };

  for (std::size_t idx = 0; idx < min_states_.size(); ++idx) {
    std::map<int, std::vector<unsigned char>> grouped;
    for (int symbol = 0; symbol < kAsciiLimit; ++symbol) {
      const int target = min_states_[idx].transitions[symbol];
      if (target >= 0) {
        grouped[target].push_back(static_cast<unsigned char>(symbol));
      }
    }
    for (auto &entry : grouped) {
      std::sort(entry.second.begin(), entry.second.end());
    }
    oss << "    case " << idx << ":\n";
    oss << "      switch (ch) {\n";
    if (grouped.empty()) {
      oss << "        default:\n";
      oss << "          return -1;\n";
    } else {
      for (const auto &entry : grouped) {
        for (unsigned char symbol : entry.second) {
          oss << "        case " << char_literal(symbol) << ":\n";
        }
        oss << "          return " << entry.first << ";\n";
      }
      oss << "        default:\n";
      oss << "          return -1;\n";
    }
    oss << "      }\n";
  }
  oss << "    default:\n";
  oss << "      return -1;\n";
  oss << "  }\n";
  oss << "  return -1;\n";
  oss << "}\n\n";

  oss << "bool Lexer::IsAccepting(int state) {\n";
  oss << "  return state >= 0 && state < kStateCount && kAccept[state];\n";
  oss << "}\n\n";

  oss << "int Lexer::AcceptCode(int state) {\n";
  oss << "  return (state >= 0 && state < kStateCount) ? kCodes[state] : -1;\n";
  oss << "}\n\n";

  oss << "const char* Lexer::AcceptRule(int state) {\n";
  oss << "  return (state >= 0 && state < kStateCount) ? kRules[state] : \"\";\n";
  oss << "}\n\n";

  oss << "Token Lexer::NextToken() {\n";
  oss << "  while (true) {\n";
  oss << "    if (cursor_ >= input_.size()) {\n";
  oss << "      return {-1, \"\", \"EOF\", line_, column_};\n";
  oss << "    }\n";
  oss << "    int state = kStartState;\n";
  oss << "    int last_accept = -1;\n";
  oss << "    std::size_t last_cursor = cursor_;\n";
  oss << "    std::size_t last_line = line_;\n";
  oss << "    std::size_t last_column = column_;\n";
  oss << "    std::size_t scan_cursor = cursor_;\n";
  oss << "    std::size_t scan_line = line_;\n";
  oss << "    std::size_t scan_column = column_;\n";
  oss << "    while (scan_cursor < input_.size()) {\n";
  oss << "      unsigned char raw = static_cast<unsigned char>(input_[scan_cursor]);\n";
  oss << "      int next = NextState(state, raw);\n";
  oss << "      if (next == -1) {\n";
  oss << "        break;\n";
  oss << "      }\n";
  oss << "      char consumed = input_[scan_cursor];\n";
  oss << "      ++scan_cursor;\n";
  oss << "      if (consumed == '\\n' || consumed == '\\r') {\n";
  oss << "        ++scan_line;\n";
  oss << "        scan_column = 1;\n";
  oss << "      } else {\n";
  oss << "        ++scan_column;\n";
  oss << "      }\n";
  oss << "      state = next;\n";
  oss << "      if (IsAccepting(state)) {\n";
  oss << "        last_accept = state;\n";
  oss << "        last_cursor = scan_cursor;\n";
  oss << "        last_line = scan_line;\n";
  oss << "        last_column = scan_column;\n";
  oss << "      }\n";
  oss << "    }\n";
  oss << "    if (last_accept == -1) {\n";
  oss << "      throw std::runtime_error(\"Unrecognized token encountered.\");\n";
  oss << "    }\n";
  oss << "    if (last_cursor == cursor_) {\n";
  oss << "      throw std::runtime_error(\"Zero-length token matched.\");\n";
  oss << "    }\n";
  oss << "    std::string lexeme = input_.substr(cursor_, last_cursor - cursor_);\n";
  oss << "    Token token;\n";
  oss << "    token.code = AcceptCode(last_accept);\n";
  oss << "    token.lexeme = lexeme;\n";
  oss << "    token.rule = AcceptRule(last_accept);\n";
  oss << "    token.line = line_;\n";
  oss << "    token.column = column_;\n";
  oss << "    cursor_ = last_cursor;\n";
  oss << "    line_ = last_line;\n";
  oss << "    column_ = last_column;\n";
  if (!keyword_map_.empty() && id_token_code_ >= 0) {
    oss << "    if (token.code == kIdCode) {\n";
    oss << "      std::string lowered = token.lexeme;\n";
    oss << "      for (char &ch : lowered) { ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch))); }\n";
    oss << "      for (const auto &kw : kKeywords) {\n";
    oss << "        if (lowered == kw.lexeme) {\n";
    oss << "          token.code = kw.code;\n";
    oss << "          token.rule = kw.rule;\n";
    oss << "          break;\n";
    oss << "        }\n";
    oss << "      }\n";
    oss << "    }\n";
  }
  oss << "    if (token.code <= 0) {\n";
  oss << "      continue;\n";
  oss << "    }\n";
  oss << "    return token;\n";
  oss << "  }\n";
  oss << "}\n\n";

  oss << "}  // namespace generated\n\n";

  oss << "int main(int argc, char** argv) {\n";
  oss << "  if (argc < 3) {\n";
  oss << "    std::cerr << \"Usage: \" << argv[0] << \" <source> <output>\\n\";\n";
  oss << "    return 1;\n";
  oss << "  }\n";
  oss << "  std::ifstream source(argv[1], std::ios::binary);\n";
  oss << "  if (!source) {\n";
  oss << "    std::cerr << \"Failed to open input file\\n\";\n";
  oss << "    return 1;\n";
  oss << "  }\n";
  oss << "  std::ostringstream buffer;\n";
  oss << "  buffer << source.rdbuf();\n";
  oss << "  generated::Lexer lexer(buffer.str());\n";
  oss << "  std::ofstream output(argv[2]);\n";
  oss << "  if (!output) {\n";
  oss << "    std::cerr << \"Failed to open output file\\n\";\n";
  oss << "    return 1;\n";
  oss << "  }\n";
  oss << "  try {\n";
  oss << "    std::size_t index = 1;\n";
  oss << "    while (true) {\n";
  oss << "      generated::Token token = lexer.NextToken();\n";
  oss << "      if (token.code == -1) {\n";
  oss << "        break;\n";
  oss << "      }\n";
  oss << "      output << index++ << '\\t' << token.code << '\\t' << token.rule\n";
  oss << "             << '\\t' << token.lexeme << '\\t' << token.line << '\\t'\n";
  oss << "             << token.column << '\\n';\n";
  oss << "    }\n";
  oss << "  } catch (const std::exception &ex) {\n";
  oss << "    std::cerr << \"Lexical error: \" << ex.what() << '\\n';\n";
  oss << "    return 2;\n";
  oss << "  }\n";
  oss << "  return 0;\n";
  oss << "}\n";

  artifacts_.generated_code = oss.str();
  return true;
}

std::string RegexPipeline::BuildStateTransitionSummary(const NfaState &state) const {
  std::ostringstream oss;
  bool first = true;
  for (const auto &entry : state.transitions) {
    std::vector<char> chars = {entry.first};
    AppendSummary(oss, first,
                  DescribeChars(chars) + "->" + FormatStateSet(entry.second));
  }
  if (!state.epsilon.empty()) {
    AppendSummary(oss, first, "EPS->" + FormatStateSet(state.epsilon));
  }
  return oss.str();
}

std::string RegexPipeline::BuildStateTransitionSummary(const DfaState &state) const {
  std::map<int, std::vector<char>> grouped;
  for (const auto &entry : state.transitions) {
    grouped[entry.second].push_back(entry.first);
  }
  std::ostringstream oss;
  bool first = true;
  for (const auto &group : grouped) {
    AppendSummary(oss, first,
                  DescribeChars(group.second) + "->" + std::to_string(group.first));
  }
  return oss.str();
}

std::string RegexPipeline::BuildStateTransitionSummary(const MinState &state) const {
  std::map<int, std::vector<char>> grouped;
  for (char symbol : alphabet_) {
    const int next = state.transitions[static_cast<unsigned char>(symbol)];
    if (next >= 0) {
      grouped[next].push_back(symbol);
    }
  }
  std::ostringstream oss;
  bool first = true;
  for (const auto &group : grouped) {
    AppendSummary(oss, first,
                  DescribeChars(group.second) + "->" + std::to_string(group.first));
  }
  return oss.str();
}

std::vector<RegexPipeline::RegexToken> RegexPipeline::TokenizeRegex(
    const std::string &expression, std::string *error_message) const {
  std::vector<RegexToken> tokens;
  bool escaping = false;
  for (std::size_t i = 0; i < expression.size(); ++i) {
    char ch = expression[i];
    if (!escaping && ch == '\\') {
      escaping = true;
      continue;
    }
    if (escaping) {
      RegexToken token;
      token.type = RegexToken::Type::kLiteral;
      switch (ch) {
        case 'n': token.characters.push_back('\n'); break;
        case 't': token.characters.push_back('\t'); break;
        case 'r': token.characters.push_back('\r'); break;
        default: token.characters.push_back(ch); break;
      }
      tokens.push_back(token);
      escaping = false;
      continue;
    }
    switch (ch) {
      case '|': tokens.push_back({RegexToken::Type::kUnion, {}}); break;
      case '*': tokens.push_back({RegexToken::Type::kStar, {}}); break;
      case '+': tokens.push_back({RegexToken::Type::kPlus, {}}); break;
      case '?': tokens.push_back({RegexToken::Type::kQuestion, {}}); break;
      case '(': tokens.push_back({RegexToken::Type::kLParen, {}}); break;
      case ')': tokens.push_back({RegexToken::Type::kRParen, {}}); break;
      case '[': {
        RegexToken token;
        token.type = RegexToken::Type::kCharClass;
        std::set<char> chars;
        bool negate = false;
        ++i;
        if (i < expression.size() && expression[i] == '^') {
          negate = true;
          ++i;
        }
        bool done = false;
        bool has_previous = false;
        char previous = 0;
        while (i < expression.size()) {
          char current = expression[i];
          if (current == ']' && chars.empty()) {
            chars.insert(']');
            previous = ']';
            has_previous = true;
            ++i;
            continue;
          }
          if (current == ']') {
            done = true;
            break;
          }
          if (current == '\\') {
            ++i;
            if (i >= expression.size()) {
              if (error_message != nullptr) {
                *error_message = "Unterminated escape in character class.";
              }
              return {};
            }
            current = expression[i];
            if (current == 'n') current = '\n';
            else if (current == 't') current = '\t';
            else if (current == 'r') current = '\r';
          }
          if (current == '-' && has_previous && i + 1 < expression.size() &&
              expression[i + 1] != ']') {
            ++i;
            char range_end = expression[i];
            if (range_end == '\\') {
              ++i;
              if (i >= expression.size()) {
                if (error_message != nullptr) {
                  *error_message = "Invalid range escape.";
                }
                return {};
              }
              range_end = expression[i];
            }
            if (range_end == 'n') range_end = '\n';
            else if (range_end == 't') range_end = '\t';
            else if (range_end == 'r') range_end = '\r';
            char start_char = previous;
            char end_char = range_end;
            if (end_char < start_char) {
              std::swap(end_char, start_char);
            }
            for (int c = static_cast<unsigned char>(start_char);
                 c <= static_cast<unsigned char>(end_char); ++c) {
              chars.insert(static_cast<char>(c));
            }
            ++i;
            has_previous = false;
            continue;
          }
          chars.insert(current);
          previous = current;
          has_previous = true;
          ++i;
        }
        if (!done) {
          if (error_message != nullptr) {
            *error_message = "Unterminated character class.";
          }
          return {};
        }
        if (negate) {
          std::set<char> complement;
          for (int c = 0; c < kAsciiLimit; ++c) {
            char value = static_cast<char>(c);
            if (chars.count(value) == 0) {
              complement.insert(value);
            }
          }
          chars.swap(complement);
        }
        if (chars.empty()) {
          if (error_message != nullptr) {
            *error_message = "Empty character class.";
          }
          return {};
        }
        token.characters.assign(chars.begin(), chars.end());
        tokens.push_back(token);
        break;
      }
      default: {
        RegexToken token;
        token.type = RegexToken::Type::kLiteral;
        token.characters.push_back(ch);
        tokens.push_back(token);
        break;
      }
    }
  }
  if (escaping) {
    if (error_message != nullptr) {
      *error_message = "Dangling escape sequence.";
    }
    return {};
  }
  return tokens;
}

std::vector<RegexPipeline::RegexToken> RegexPipeline::InsertConcatTokens(
    const std::vector<RegexToken> &tokens) const {
  std::vector<RegexToken> output;
  auto is_operand = [](RegexToken::Type type) {
    return type == RegexToken::Type::kLiteral ||
           type == RegexToken::Type::kCharClass ||
           type == RegexToken::Type::kRParen ||
           type == RegexToken::Type::kStar ||
           type == RegexToken::Type::kPlus ||
           type == RegexToken::Type::kQuestion;
  };
  auto can_follow = [](RegexToken::Type type) {
    return type == RegexToken::Type::kLiteral ||
           type == RegexToken::Type::kCharClass ||
           type == RegexToken::Type::kLParen;
  };
  for (std::size_t i = 0; i < tokens.size(); ++i) {
    output.push_back(tokens[i]);
    if (i + 1 < tokens.size() && is_operand(tokens[i].type) &&
        can_follow(tokens[i + 1].type)) {
      RegexToken concat;
      concat.type = RegexToken::Type::kConcat;
      output.push_back(concat);
    }
  }
  return output;
}

std::vector<RegexPipeline::RegexToken> RegexPipeline::ToPostfix(
    const std::vector<RegexToken> &tokens, std::string *error_message) const {
  std::vector<RegexToken> output;
  std::stack<RegexToken> operators;
  auto precedence = [](RegexToken::Type type) {
    switch (type) {
      case RegexToken::Type::kUnion:
        return 1;
      case RegexToken::Type::kConcat:
        return 2;
      case RegexToken::Type::kStar:
      case RegexToken::Type::kPlus:
      case RegexToken::Type::kQuestion:
        return 3;
      default:
        return 0;
    }
  };
  for (const RegexToken &token : tokens) {
    switch (token.type) {
      case RegexToken::Type::kLiteral:
      case RegexToken::Type::kCharClass:
        output.push_back(token);
        break;
      case RegexToken::Type::kUnion:
      case RegexToken::Type::kConcat:
      case RegexToken::Type::kStar:
      case RegexToken::Type::kPlus:
      case RegexToken::Type::kQuestion:
        while (!operators.empty() &&
               operators.top().type != RegexToken::Type::kLParen &&
               precedence(operators.top().type) >= precedence(token.type)) {
          output.push_back(operators.top());
          operators.pop();
        }
        operators.push(token);
        break;
      case RegexToken::Type::kLParen:
        operators.push(token);
        break;
      case RegexToken::Type::kRParen:
        while (!operators.empty() &&
               operators.top().type != RegexToken::Type::kLParen) {
          output.push_back(operators.top());
          operators.pop();
        }
        if (operators.empty()) {
          if (error_message != nullptr) {
            *error_message = "Mismatched parentheses.";
          }
          return {};
        }
        operators.pop();
        break;
    }
  }
  while (!operators.empty()) {
    if (operators.top().type == RegexToken::Type::kLParen) {
      if (error_message != nullptr) {
        *error_message = "Mismatched parentheses.";
      }
      return {};
    }
    output.push_back(operators.top());
    operators.pop();
  }
  return output;
}

bool RegexPipeline::IsKeywordRegex(const std::string &regex, std::string *lexeme_lower) const {
  // 只接受由字母或 [Xx] 这种大小写包的纯字面关键词。
  if (regex.empty()) {
    return false;
  }
  std::string lowered;
  for (std::size_t i = 0; i < regex.size();) {
    char ch = regex[i];
    if (std::isalpha(static_cast<unsigned char>(ch)) != 0) {
      lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
      ++i;
      continue;
    }
    if (ch == '[') {
      if (i + 3 >= regex.size() || regex[i + 3] != ']') {
        return false;
      }
      char a = regex[i + 1];
      char b = regex[i + 2];
      if (std::isalpha(static_cast<unsigned char>(a)) == 0 ||
          std::isalpha(static_cast<unsigned char>(b)) == 0) {
        return false;
      }
      if (std::tolower(static_cast<unsigned char>(a)) !=
          std::tolower(static_cast<unsigned char>(b))) {
        return false;
      }
      lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(a))));
      i += 4;
      continue;
    }
    return false;
  }
  if (lowered.empty()) {
    return false;
  }
  if (lexeme_lower != nullptr) {
    *lexeme_lower = lowered;
  }
  return true;
}

}  // namespace task1
