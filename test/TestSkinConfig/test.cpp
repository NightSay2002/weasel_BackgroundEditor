#include "stdafx.h"
#include <WeaselUI.h>
#include <WeaselIPC.h>
#include <ResponseParser.h>
#include <rime_api.h>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

CAppModule _Module;
void LoadWeaselStyleForPreview(RimeConfig*, weasel::UI*);
void ApplyWeaselSchemaStyle(RimeConfig*, weasel::UI*);

void Check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
  std::cout << "PASS " << message << std::endl;
}

struct Config {
  RimeConfig value{};
  explicit Config(const std::string& yaml) {
    if (!rime_get_api()->config_load_string(&value, yaml.c_str()))
      throw std::runtime_error("cannot load config fixture");
  }
  ~Config() { rime_get_api()->config_close(&value); }
};

bool SameSkin(const weasel::UIStyle& a, const weasel::UIStyle& b) {
  return a.background_image == b.background_image &&
      a.background_image_mode == b.background_image_mode &&
      a.background_image_opacity == b.background_image_opacity &&
      a.skin_layout == b.skin_layout && a.skin_width == b.skin_width &&
      a.skin_height == b.skin_height && a.skin_left == b.skin_left &&
      a.skin_top == b.skin_top && a.skin_right == b.skin_right &&
      a.skin_bottom == b.skin_bottom &&
      a.skin_preedit_left == b.skin_preedit_left &&
      a.skin_preedit_top == b.skin_preedit_top &&
      a.skin_preedit_right == b.skin_preedit_right &&
      a.skin_preedit_bottom == b.skin_preedit_bottom &&
      a.skin_candidate_left == b.skin_candidate_left &&
      a.skin_candidate_top == b.skin_candidate_top &&
      a.skin_candidate_right == b.skin_candidate_right &&
      a.skin_candidate_bottom == b.skin_candidate_bottom;
}

void Inheritance(bool horizontal) {
  const std::string direction = horizontal ? "horizontal" : "vertical";
  Config global("style:\n  horizontal: " + std::string(horizontal ? "true" : "false") +
      "\n  background_" + direction + ":\n"
      "    path: ''\n    mode: 4\n    opacity: 204\n"
      "    skin_layout: 1\n    skin_width: 414\n    skin_height: 217\n"
      "    skin_left: 119\n    skin_top: 164\n    skin_right: 294\n    skin_bottom: 52\n"
      "    skin_preedit_left: 67\n    skin_preedit_top: 126\n"
      "    skin_preedit_right: 112\n    skin_preedit_bottom: 67\n"
      "    skin_candidate_left: 42\n    skin_candidate_top: 167\n"
      "    skin_candidate_right: 149\n    skin_candidate_bottom: 21\n");
  weasel::UI ui;
  LoadWeaselStyleForPreview(&global.value, &ui);
  const auto expected = ui.style();
  Check(expected.skin_width == 414 && expected.skin_layout == 1,
        "global config loads authored skin geometry");
  Config schema("schema:\n  schema_id: test\nstyle:\n  font_point: 22\n");
  ApplyWeaselSchemaStyle(&schema.value, &ui);
  Check(SameSkin(expected, ui.style()) && ui.style().font_point == 22,
        horizontal ? "horizontal skin survives schema style overlay"
                   : "vertical skin survives schema style overlay");
  Config replacement("style:\n  background_" + direction +
      ":\n    path: ''\n    mode: 0\n");
  ApplyWeaselSchemaStyle(&replacement.value, &ui);
  Check(ui.style().background_image_mode == weasel::UIStyle::IMAGE_FILL &&
        ui.style().skin_width == 0 && ui.style().skin_layout == 0 &&
        ui.style().skin_preedit_left == 0 && ui.style().skin_candidate_top == 0,
        "explicit replacement clears geometry from previous skin");
}

void Live(const wchar_t* config_path) {
  std::ifstream file(config_path);
  if (!file) throw std::runtime_error("cannot read live config");
  std::ostringstream yaml; yaml << file.rdbuf();
  Config config(yaml.str());
  weasel::UI preview;
  LoadWeaselStyleForPreview(&config.value, &preview);
  const auto expected = preview.style();
  Check(expected.skin_layout == 1 && !expected.background_image.empty(),
        "live reference is an authored skin with an existing image");
  weasel::Client client;
  Check(client.Connect(), "connect to installed input service");
  client.StartSession();
  std::cout << "LIVE session started" << std::endl;
  weasel::UIStyle received;
  weasel::Context context;
  weasel::Status status;
  weasel::Config client_config;
  std::wstring commit;
  weasel::ResponseParser parser(&commit, &context, &status, &client_config, &received);
  auto read = [&] { return client.GetResponseData(std::ref(parser)); };
  read();
  std::cout << "LIVE initial style received" << std::endl;
  client.ProcessKeyEvent(weasel::KeyEvent(L'h', 0)); read();
  client.ProcessKeyEvent(weasel::KeyEvent(L'h', 0)); read();
  client.ClearComposition();
  client.EndSession();
  std::cout << "LIVE skin=" << received.skin_layout << " size=" << received.skin_width
            << 'x' << received.skin_height << " preedit=" << received.skin_preedit_left
            << ',' << received.skin_preedit_top << " candidates="
            << received.skin_candidate_left << ',' << received.skin_candidate_top
            << " count=" << context.cinfo.candies.size() << std::endl;
  Check(!context.cinfo.candies.empty(), "real input returns candidates without committing text");
  Check(received.comment_font_point == 0,
        "installed server disables candidate annotation fonts");
  for (const auto& comment : context.cinfo.comments)
    Check(comment.str.empty(), "installed server returns no candidate annotation");
  Check(SameSkin(expected, received),
        "installed server schema and IPC preserve exactly the preview skin geometry");
}

int wmain(int argc, wchar_t** argv) {
  _Module.Init(nullptr, GetModuleHandle(nullptr));
  int result = 0;
  try {
    if (argc == 3 && std::wstring(argv[1]) == L"--live") Live(argv[2]);
    else { Inheritance(true); Inheritance(false); }
  } catch (const std::exception& error) {
    std::cerr << "FAIL " << error.what() << std::endl; result = 1;
  } catch (...) {
    std::cerr << "FAIL unexpected IPC exception" << std::endl; result = 1;
  }
  _Module.Term();
  return result;
}
