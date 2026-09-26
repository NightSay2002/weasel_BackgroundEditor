#include <windows.h>
#include <boost/archive/text_woarchive.hpp>
#include <boost/archive/text_wiarchive.hpp>
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <ResponseParser.h>
#define weasel weasel_legacy
#include "LegacyIPCData.h"
#undef weasel

void check(bool success, const char* message) {
  if (!success) throw std::runtime_error(message);
  std::cout << "PASS " << message << '\n';
}
template<typename T> std::wstring encode(T& value) {
  std::wstringstream buffer;
  { boost::archive::text_woarchive archive(buffer); archive << value; }
  return buffer.str();
}
int main() {
  try {
    weasel::UIStyle current;
    weasel_legacy::UIStyle legacy;
    current.font_face = legacy.font_face = L"Microsoft JhengHei";
    current.min_width = legacy.min_width = 168;
    current.background_image = L"C:\\images\\背景.png";
    current.background_image_mode = weasel::UIStyle::IMAGE_FIT;
    current.background_image_opacity = 138;
    current.skin_layout = 1;
    const auto payload = encode(current);
    check(payload == encode(legacy), "style archive identical to official 0.17.4");
    std::wstringstream stream(payload);
    boost::archive::text_wiarchive reader(stream);
    weasel_legacy::UIStyle old_client;
    reader >> old_client;
    check(old_client.font_face == current.font_face && old_client.min_width == 168,
          "legacy client decodes new server base style");
    weasel::UIStyle result;
    weasel::ResponseParser parser(nullptr, nullptr, nullptr, nullptr, &result);
    parser.Feed(L"action=style,background");
    parser.Feed(L"style=" + payload);
    parser.Feed(L"background.path=" + current.background_image);
    parser.Feed(L"background.mode=1");
    parser.Feed(L"background.opacity=138");
    parser.Feed(L"background.skin_layout=1");
    parser.Feed(L"background.skin_left=150");
    parser.Feed(L"background.skin_candidate_top=80");
    check(result.skin_layout == 1 && result.skin_left == 150 && result.skin_candidate_top == 80,
          "pixel-repeat layout and authored positions survive IPC");
    check(result.background_image == current.background_image &&
          result.background_image_mode == weasel::UIStyle::IMAGE_FIT &&
          result.background_image_opacity == 138, "new client receives image extension");
    parser.Feed(L"background.opacity=999"); parser.Feed(L"background.mode=-1");
    parser.Feed(L"background.mode=1x"); parser.Feed(L"background.opacity=invalid");
    check(result.background_image_mode == weasel::UIStyle::IMAGE_FIT &&
          result.background_image_opacity == 138, "invalid extension values rejected");
    parser.Feed(L"style=" + encode(legacy));
    check(result.background_image.empty() && result.background_image_opacity == 255 && result.skin_layout == 0,
          "legacy server resets image extension to defaults");
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "FAIL " << error.what() << '\n'; return 1;
  }
}
