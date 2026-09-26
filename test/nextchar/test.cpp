#define RIME_IMPORTS
#include <rime_api.h>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

RimeApi* api;
void check(bool ok, const std::string& message) {
  if (!ok) throw std::runtime_error(message);
  std::cout << "PASS " << message << std::endl;
}
std::vector<std::string> menu(RimeSessionId session) {
  RIME_STRUCT(RimeContext, context);
  std::vector<std::string> result;
  if (api->get_context(session, &context)) {
    for (int i = 0; i < context.menu.num_candidates; ++i)
      result.emplace_back(context.menu.candidates[i].text);
    api->free_context(&context);
  }
  return result;
}
std::string commit(RimeSessionId session) {
  RIME_STRUCT(RimeCommit, result);
  if (!api->get_commit(session, &result)) return "";
  std::string text(result.text);
  api->free_commit(&result);
  return text;
}
void key(RimeSessionId session, int code) { api->process_key(session, code, 0); }
void reset(RimeSessionId session) {
  key(session, 0xff1b);
  api->clear_composition(session);
  commit(session);
}
void type(RimeSessionId session, int code, const std::string& expected) {
  key(session, code);
  check(!menu(session).empty(), "typing opens candidates");
  key(session, ' ');
  check(commit(session) == expected, "commit " + expected + " exactly once");
}
void single(const std::vector<std::string>& words) {
  check(!words.empty() && words.size() <= 7, "one to seven predictions");
  for (auto& word : words) {
    size_t codepoints = 0;
    for (unsigned char c : word) if ((c & 0xc0) != 0x80) ++codepoints;
    check(codepoints == 1, "single character " + word);
  }
}
int main(int argc, char** argv) {
  if (argc != 3) return 2;
  const std::string shared = argv[1], user = argv[2];
  RIME_STRUCT(RimeTraits, traits);
  traits.shared_data_dir = shared.c_str();
  traits.user_data_dir = user.c_str();
  traits.app_name = "rime.nextchar_test";
  traits.log_dir = user.c_str();
  api = rime_get_api();
  api->setup(&traits);
  api->deployer_initialize(&traits);
  api->initialize(&traits);
  int result = 0;
  try {
    check(api->find_module("predict") != nullptr, "predict module loaded");
    check(api->deploy_config_file("default.yaml", "config_version"), "deploy default settings");
    check(api->deploy_schema((user + "/test.schema.yaml").c_str()), "deploy fixture");
    check(api->deploy_schema((user + "/missing.schema.yaml").c_str()), "deploy missing-db fixture");
    auto a = api->create_session(), b = api->create_session();
    check(a && b && api->select_schema(a, "test") && api->select_schema(b, "test"), "two sessions");
    type(a, 'a', u8"香");
    auto first = menu(a);
    single(first);
    check(first[0] == u8"港", "Hong Kong is first prediction");
    type(b, 'b', u8"我");
    check(menu(b).at(0) == u8"哋", "Cantonese 我哋 available first");
    check(menu(a) == first, "sessions do not share prediction state");
    key(a, '1');
    check(commit(a) == u8"港", "number selects prediction without repeating prefix");
    single(menu(a));
    auto second = menu(a);
    check(second.at(0) == u8"地", "longer 香港 context wins over 港 suffix");
    key(a, ' ');
    check(commit(a) == second[0], "space chains next character");
    reset(a);
    type(a, 'c', u8"唔");
    single(menu(a));
    auto cantonese = menu(a);
    check(std::find(cantonese.begin(), cantonese.end(), u8"該") != cantonese.end(), "Cantonese 唔該 present");
    key(a, 0xff1b);
    check(menu(a).empty() && commit(a).empty(), "Escape dismisses without commit");
    type(a, 'e', u8"𠀀");
    type(a, 'a', u8"香");
    check(menu(a).at(0) == u8"港", "supplementary Han context falls back safely");
    reset(a);
    type(a, 'a', u8"香");
    key(a, 0xff08);
    check(menu(a).empty() && commit(a).empty(), "Backspace dismisses without commit");
    type(a, 'a', u8"香");
    auto arrow_menu = menu(a);
    key(a, 0xff54);
    key(a, 0xff0d);
    check(commit(a) == arrow_menu.at(1), "Down then Enter selects second prediction");
    reset(a);
    type(a, 'a', u8"香");
    key(a, 'b');
    check(commit(a).empty() && menu(a).at(0) == u8"我", "new code replaces prediction without commit");
    reset(a);
    type(a, 'a', u8"香");
    key(a, ',');
    check(commit(a) == u8"，" && menu(a).empty(), "punctuation does not accept prediction");
    type(a, 'a', u8"香");
    api->set_property(a, "prediction_reset", "focus-out-test");
    check(menu(a).empty() && commit(a).empty(), "focus reset dismisses without commit");
    type(a, 'a', u8"香");
    api->set_option(a, "ascii_mode", True);
    check(menu(a).empty(), "English mode clears prediction");
    api->set_option(a, "ascii_mode", False);
    type(a, 'a', u8"香");
    api->set_option(a, "prediction", False);
    check(menu(a).empty(), "prediction switch clears menu");
    type(a, 'a', u8"香");
    check(menu(a).empty(), "disabled prediction keeps normal typing");
    api->destroy_session(a);
    api->destroy_session(b);
    auto missing = api->create_session();
    check(api->select_schema(missing, "missing"), "select missing-db fixture");
    type(missing, 'a', u8"香");
    check(menu(missing).empty(), "missing database falls back to ordinary input");
    api->destroy_session(missing);
    check(api->deploy_schema((shared + "/luna_quanpin.schema.yaml").c_str()), "deploy reverse-lookup dependency");
    check(api->deploy_schema((user + "/quick5.schema.yaml").c_str()), "deploy real quick5 with custom patch");
    auto quick = api->create_session();
    check(api->select_schema(quick, "quick5"), "select real quick5");
    key(quick, 'h'); key(quick, 'a');
    RimeCandidateListIterator iterator = {};
    int index = -1;
    if (api->candidate_list_begin(quick, &iterator)) {
      while (api->candidate_list_next(&iterator)) {
        if (std::string(iterator.candidate.text) == u8"香") { index = iterator.index; break; }
        if (iterator.index > 500) break;
      }
      api->candidate_list_end(&iterator);
    }
    check(index >= 0, "quick5 ha contains 香");
    check(api->select_candidate(quick, index), "select real quick5 candidate");
    check(commit(quick) == u8"香", "real quick5 commits only 香");
    single(menu(quick));
    check(menu(quick)[0] == u8"港", "real quick5 shows next-character predictions");
    key(quick, '['); key(quick, ']');
    check(commit(quick).empty() && !menu(quick).empty(), "paging keys do not commit prediction or punctuation");
    api->destroy_session(quick);
  } catch (const std::exception& error) {
    std::cerr << "FAIL " << error.what() << std::endl;
    result = 1;
  }
  api->finalize();
  return result;
}
