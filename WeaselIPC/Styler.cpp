#include "stdafx.h"
#include "Deserializer.h"
#include "Styler.h"

using namespace weasel;

Styler::Styler(weasel::ResponseParser* pTarget) : Deserializer(pTarget) {}

Styler::~Styler() {}

void Styler::Store(weasel::Deserializer::KeyType const& key,
                   std::wstring const& value) {
  if (!m_pTarget->p_style)
    return;

  UIStyle& sty = *m_pTarget->p_style;
  if (key[0] == L"background") {
    if (key.size() != 2) return;
    if (key[1] == L"path") sty.background_image = value;
    else {
      try {
        size_t end = 0;
        const int number = std::stoi(value, &end);
        if (end != value.size()) return;
        if (key[1] == L"mode" && number >= 0 && number <= 4)
          sty.background_image_mode = static_cast<UIStyle::BackgroundImageMode>(number);
        if (key[1] == L"opacity" && number >= 0 && number <= 255)
          sty.background_image_opacity = number;
        if (key[1] == L"separate_preedit" && (number == 0 || number == 1))
          sty.separate_preedit_background = number != 0;
        if (key[1] == L"preedit_area_color")
          sty.preedit_area_back_color = number;
        if (key[1] == L"skin_width") sty.skin_width = number;
        if (key[1] == L"skin_layout" && number >= 0 && number <= 1) sty.skin_layout = number;
        if (key[1] == L"skin_height") sty.skin_height = number;
        if (key[1] == L"skin_left") sty.skin_left = number;
        if (key[1] == L"skin_top") sty.skin_top = number;
        if (key[1] == L"skin_right") sty.skin_right = number;
        if (key[1] == L"skin_bottom") sty.skin_bottom = number;
        if (key[1] == L"skin_preedit_top") sty.skin_preedit_top = number;
        if (key[1] == L"skin_preedit_bottom") sty.skin_preedit_bottom = number;
        if (key[1] == L"skin_preedit_left") sty.skin_preedit_left = number;
        if (key[1] == L"skin_preedit_right") sty.skin_preedit_right = number;
        if (key[1] == L"skin_candidate_top") sty.skin_candidate_top = number;
        if (key[1] == L"skin_candidate_bottom") sty.skin_candidate_bottom = number;
        if (key[1] == L"skin_candidate_left") sty.skin_candidate_left = number;
        if (key[1] == L"skin_candidate_right") sty.skin_candidate_right = number;
      } catch (const std::exception&) {}
    }
    return;
  }
  // Keep the original 0.17.4 archive layout; old clients ignore the new action.
  sty.background_image.clear();
  sty.background_image_mode = UIStyle::IMAGE_FILL;
  sty.background_image_opacity = 255;
  sty.separate_preedit_background = false;
  sty.skin_width = sty.skin_height = 0;
  sty.skin_layout = 0;
  sty.skin_left = sty.skin_top = sty.skin_right = sty.skin_bottom = 0;
  sty.skin_preedit_top = sty.skin_preedit_bottom = 0;
  sty.skin_preedit_left = sty.skin_preedit_right = 0;
  sty.skin_candidate_top = sty.skin_candidate_bottom = 0;
  sty.skin_candidate_left = sty.skin_candidate_right = 0;
  std::wstringstream ss(value);
  boost::archive::text_wiarchive ia(ss);

  TryDeserialize(ia, sty);
  sty.preedit_area_back_color = sty.hilited_back_color;
}

weasel::Deserializer::Ptr Styler::Create(weasel::ResponseParser* pTarget) {
  return Deserializer::Ptr(new Styler(pTarget));
}
