#include "stdafx.h"
#include <RimeWithWeasel.h>
#include <ResponseParser.h>
#include "HorizontalLayout.h"
#include "VerticalLayout.h"
#include <gdiplus.h>
#include <ShellScalingApi.h>
#include <dbghelp.h>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <map>

CAppModule _Module;

void Require(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
}
std::string Read(const fs::path& path) {
  std::ifstream input(path, std::ios::binary);
  Require(bool(input), "cannot read input file");
  return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}
std::string Json(const std::string& value) {
  std::ostringstream out; out << '"';
  for (unsigned char c : value) {
    if (c == '"' || c == '\\') out << '\\' << c;
    else if (c < 32) {
      const char hex[] = "0123456789abcdef";
      out << "\\u00" << hex[c >> 4] << hex[c & 15];
    } else out << c;
  }
  out << '"'; return out.str();
}
std::string Rect(CRect r) {
  return "[" + std::to_string(r.left) + "," + std::to_string(r.top) + "," +
      std::to_string(r.right) + "," + std::to_string(r.bottom) + "]";
}
bool Inside(CRect outer, CRect inner) {
  return inner.IsRectEmpty() || (outer.left <= inner.left && outer.top <= inner.top &&
      outer.right >= inner.right && outer.bottom >= inner.bottom);
}
struct Yaml {
  RimeConfig value{};
  explicit Yaml(const fs::path& path) {
    Require(rime_get_api()->config_load_string(&value, Read(path).c_str()), "invalid scenario YAML");
  }
  ~Yaml() { rime_get_api()->config_close(&value); }
  std::string String(const std::string& key) {
    const char* result = rime_get_api()->config_get_cstring(&value, key.c_str());
    return result ? result : "";
  }
  bool Flag(const std::string& key) {
    Bool value = False; rime_get_api()->config_get_bool(&this->value, key.c_str(), &value);
    return value != False;
  }
  int Size(const std::string& key) { return rime_get_api()->config_list_size(&value, key.c_str()); }
};

struct Session {
  RimeWithWeaselHandler& handler;
  DWORD id = 0;
  weasel::Context context;
  weasel::Status status;
  weasel::Config config;
  weasel::UIStyle style;
  std::wstring commit;
  std::unique_ptr<weasel::ResponseParser> parser;
  weasel::RequestHandler::EatLine receive = [this](std::wstring& body) {
    // TSF starts each response with a fresh context but retains its last style.
    if (body.rfind(L"action=", 0) == 0) {
      context.clear(); commit.clear(); config = weasel::Config();
      parser = std::make_unique<weasel::ResponseParser>(&commit, &context, &status, &config, &style);
    }
    std::wistringstream lines(body); std::wstring line;
    while (std::getline(lines, line)) parser->Feed(line);
    return true;
  };
  explicit Session(RimeWithWeaselHandler& h) : handler(h) {
    wchar_t info[] = L"action=session\nsession.client_app=weaseldev.exe\nsession.client_type=tsf\n.\n";
    id = handler.AddSession(info, receive);
    Require(id != 0, "isolated Rime session creation failed");
    handler.SetOption(id, "ascii_mode", false);
  }
  ~Session() { if (id) handler.RemoveSession(id); }
  void Keys(const std::string& sequence) {
    std::istringstream tokens(sequence); std::string key;
    const std::map<std::string, int> special{{"BackSpace", 0xff08}, {"Escape", 0xff1b},
        {"Space", 0x20}, {"Return", 0xff0d}, {"Down", 0xff54}, {"Up", 0xff52}};
    while (tokens >> key) {
      auto it = special.find(key);
      if (it != special.end()) handler.ProcessKeyEvent(weasel::KeyEvent(it->second, 0), id, receive);
      else for (unsigned char c : key) {
        Require(c >= 32 && c < 127, "keys must be ASCII or a supported named key");
        handler.ProcessKeyEvent(weasel::KeyEvent(c, 0), id, receive);
      }
    }
  }
};

struct Frame {
  int width = 0, height = 0;
  bool pixels = false;
};
Frame SaveFrame(weasel::UI& ui, const fs::path& output) {
  const auto size = ui.GetPreviewSize();
  Require(size.cx > 0 && size.cy > 0 && size.cx <= 16384 && size.cy <= 16384 &&
      int64_t(size.cx) * size.cy <= 32000000, "invalid or excessive frame size");
  BITMAPINFO info{}; info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  info.bmiHeader.biWidth = size.cx; info.bmiHeader.biHeight = -size.cy;
  info.bmiHeader.biPlanes = 1; info.bmiHeader.biBitCount = 32;
  HDC dc = CreateCompatibleDC(nullptr); DWORD* pixels = nullptr;
  HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS,
      reinterpret_cast<void**>(&pixels), nullptr, 0);
  if (!bitmap) { DeleteDC(dc); throw std::runtime_error("bitmap allocation failed"); }
  HGDIOBJ old = SelectObject(dc, bitmap);
  std::fill(pixels, pixels + size.cx * size.cy, 0);
  ui.DrawPreview(dc, RECT{0, 0, size.cx, size.cy}, POINT{0, 0}); GdiFlush();
  bool drawn = std::any_of(pixels, pixels + size.cx * size.cy, [](DWORD p) { return p != 0; });
  // The production renderer uses premultiplied alpha; PNG encoding preserves it.
  Gdiplus::Status saved;
  {
    const CLSID png{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
    Gdiplus::Bitmap image(size.cx, size.cy, size.cx * 4, PixelFormat32bppPARGB,
        reinterpret_cast<BYTE*>(pixels));
    saved = image.Save(output.c_str(), &png, nullptr);
  }
  SelectObject(dc, old); DeleteObject(bitmap); DeleteDC(dc);
  Require(saved == Gdiplus::Ok, "PNG save failed");
  return {size.cx, size.cy, drawn};
}

std::string Geometry(weasel::UIStyle style, const weasel::Context& context,
                     const weasel::Status& status, UINT dpi, std::vector<std::string>& errors) {
  const bool horizontal = style.layout_type == weasel::UIStyle::LAYOUT_HORIZONTAL;
  Require(horizontal || style.layout_type == weasel::UIStyle::LAYOUT_VERTICAL,
      "development geometry checks support horizontal and vertical layouts only");
  auto resources = std::make_shared<weasel::DirectWriteResources>(style, dpi);
  std::unique_ptr<weasel::StandardLayout> layout;
  if (horizontal) layout = std::make_unique<weasel::HorizontalLayout>(style, context, status, resources);
  else layout = std::make_unique<weasel::VerticalLayout>(style, context, status, resources);
  CClientDC dc(nullptr); layout->DoLayout(dc.m_hDC, resources);
  auto size = layout->GetContentSize(); CRect bounds(0, 0, size.cx, size.cy);
  if (!Inside(bounds, layout->GetPreeditRect())) errors.emplace_back("preedit outside panel");
  if (style.background_image_mode == weasel::UIStyle::IMAGE_SKIN && style.skin_layout == 1) {
    const auto pp = layout->GetPreeditPadding(), cp = layout->GetCandidatePadding();
    if (!context.preedit.str.empty() &&
        (layout->GetPreeditRect().left != MulDiv(style.skin_preedit_left, dpi, 96) + pp.cx ||
         layout->GetPreeditRect().top != MulDiv(style.skin_preedit_top, dpi, 96) + pp.cy))
      errors.emplace_back("authored code origin moved");
    if (!context.cinfo.candies.empty() &&
        (layout->GetCandidateRect(0).left != MulDiv(style.skin_candidate_left, dpi, 96) + cp.cx ||
         layout->GetCandidateRect(0).top != MulDiv(style.skin_candidate_top, dpi, 96) + cp.cy))
      errors.emplace_back("authored list origin moved");
  }
  std::ostringstream json;
  json << "{\"dpi\":" << dpi << ",\"panel\":" << Rect(bounds)
       << ",\"preedit\":" << Rect(layout->GetPreeditRect()) << ",\"candidates\":[";
  for (size_t i = 0; i < context.cinfo.candies.size(); ++i) {
    const auto box = layout->GetCandidateRect(static_cast<int>(i));
    if (!Inside(bounds, box) || !Inside(box, layout->GetCandidateTextRect(i)) ||
        !Inside(box, layout->GetCandidateLabelRect(i)) || !Inside(box, layout->GetCandidateCommentRect(i)))
      errors.emplace_back("candidate text, comment or hit box outside bounds");
    if (!layout->GetCandidateCommentRect(i).IsRectEmpty())
      errors.emplace_back("annotation still occupies layout space");
    if (i) json << ',';
    json << "{\"text\":" << Json(wtou8(context.cinfo.candies[i].str))
         << ",\"box\":" << Rect(box) << '}';
  }
  json << "]}"; return json.str();
}

int Run(const fs::path& root) {
  Require(fs::is_regular_file(root / L".weasel-dev-sandbox"), "not an initialized development sandbox");
  const auto user = fs::canonical(root / L"user");
  const auto output = root / L"results";
  fs::create_directories(output);
  std::ofstream(output / L"report.json") << "{\"passed\":false,\"cases\":[],\"error\":\"run incomplete\"}";
  SetEnvironmentVariableW(L"WEASEL_TEST_USER_DIR", user.c_str());
  weasel::UI server;
  RimeWithWeaselHandler handler(&server, true);
  handler.Initialize();
  struct Finalize { RimeWithWeaselHandler& h; ~Finalize() { h.Finalize(); } } finalize{handler};
  Yaml cases(root / L"scenarios.yaml");
  const int count = cases.Size("cases");
  Require(count > 0 && count <= 40, "expected 1..40 scenarios");
  HWND host = CreateWindowExW(0, L"STATIC", L"WeaselDev offscreen", WS_POPUP,
      0, 0, 800, 800, nullptr, nullptr, GetModuleHandle(nullptr), nullptr);
  Require(host != nullptr, "offscreen host creation failed");
  struct Host { HWND w; ~Host() { DestroyWindow(w); } } host_guard{host};
  weasel::UI renderer;
  Require(renderer.CreatePreview(host), "production renderer creation failed");
  UINT dpi = 96, dpi_y = 96;
  GetDpiForMonitor(MonitorFromWindow(host, MONITOR_DEFAULTTONEAREST), MDT_EFFECTIVE_DPI, &dpi, &dpi_y);
  std::map<std::string, Frame> frames;
  bool passed = true;
  std::ostringstream report; report << "{\"passed\":";
  std::ostringstream results; results << '[';
  for (int n = 0; n < count; ++n) {
    const std::string base = "cases/@" + std::to_string(n) + "/";
    std::string name = cases.String(base + "name");
    Require(!name.empty() && name.size() < 80 && name.find_first_not_of(
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") == std::string::npos,
        "scenario names must be safe ASCII filenames");
    Require(!frames.count(name), "duplicate scenario name");
    std::vector<std::string> errors;
    Frame frame; std::string geometry = "null", image;
    const auto keys = cases.String(base + "keys");
    const bool real = !keys.empty();
    size_t candidates = 0;
    try {
      Session session(handler);
      if (real) session.Keys(keys);
      else {
        session.context.clear(); session.status.composing = true;
        session.context.preedit.str = u8tow(cases.String(base + "preedit"));
        if (!session.context.preedit.str.empty()) session.context.preedit.attributes.emplace_back(
            0, static_cast<int>(session.context.preedit.str.size()), weasel::HIGHLIGHTED);
        const int length = cases.Size(base + "candidates");
        Require(length <= 100, "too many synthetic candidates");
        for (int i = 0; i < length; ++i) {
          session.context.cinfo.candies.emplace_back(u8tow(cases.String(base + "candidates/@" + std::to_string(i))));
          session.context.cinfo.labels.emplace_back(std::to_wstring(i + 1));
          session.context.cinfo.comments.emplace_back(u8tow(cases.String(base + "comments/@" + std::to_string(i))));
        }
        session.context.cinfo.is_last_page = true;
      }
      candidates = session.context.cinfo.candies.size();
      if (real && std::any_of(session.context.cinfo.comments.begin(), session.context.cinfo.comments.end(),
          [](const weasel::Text& text) { return !text.str.empty(); }))
        errors.emplace_back("service response still contains candidate annotations");
      if (cases.Flag(base + "expect_candidates") && !candidates) errors.emplace_back("expected input candidates");
      if (cases.Flag(base + "expect_empty") && (candidates || !session.context.preedit.str.empty()))
        errors.emplace_back("Escape did not clear composition");
      if (candidates || !session.context.preedit.str.empty()) {
        renderer.style() = session.style;
        renderer.style().inline_preedit = false;
        renderer.style().vertical_auto_reverse = false;
        renderer.Update(session.context, session.status);
        renderer.Refresh();
        image = name + ".png";
        frame = SaveFrame(renderer, output / fs::u8path(image));
        if (!frame.pixels) errors.emplace_back("first rendered frame is blank");
        geometry = Geometry(renderer.style(), session.context, session.status, dpi, errors);
      }
    } catch (const std::exception& e) { errors.emplace_back(e.what()); }
    frames[name] = frame;
    if (errors.empty() && name == "short-again" && frames.count("short") && frames["short"].pixels) {
      const auto before = frames["short"];
      if (before.width != frame.width || before.height != frame.height)
        errors.emplace_back("shortening text did not restore the original size");
      else if (Read(output / L"short.png") != Read(output / L"short-again.png"))
        errors.emplace_back("shortening text did not restore identical renderer pixels");
    }
    passed &= errors.empty();
    if (n) results << ',';
    results << "{\"name\":" << Json(name) << ",\"source\":" << Json(real ? "Rime engine + service response parser" : "synthetic layout fixture")
        << ",\"passed\":" << (errors.empty() ? "true" : "false") << ",\"image\":" << Json(image)
        << ",\"width\":" << frame.width << ",\"height\":" << frame.height
        << ",\"candidate_count\":" << candidates << ",\"geometry\":" << geometry << ",\"errors\":[";
    for (size_t i = 0; i < errors.size(); ++i) { if (i) results << ','; results << Json(errors[i]); }
    results << "]}";
    std::cout << (errors.empty() ? "PASS " : "FAIL ") << name << ' ' << frame.width << 'x' << frame.height << '\n';
    for (const auto& error : errors) std::cout << "  " << error << '\n';
  }
  results << ']';
  report << (passed ? "true" : "false") << ",\"dpi\":" << dpi << ",\"cases\":" << results.str() << '}';
  std::ofstream file(output / L"report.json"); file << report.str();
  Require(bool(file), "report write failed");
  return passed ? 0 : 1;
}

int wmain(int argc, wchar_t** argv) {
  if (argc != 2) { std::cerr << "Usage: WeaselDev.exe <initialized-sandbox>\n"; return 2; }
  SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
  SetUnhandledExceptionFilter([](EXCEPTION_POINTERS* exception) -> LONG {
    HANDLE process = GetCurrentProcess();
    wchar_t exe[32768]{}; GetModuleFileNameW(nullptr, exe, _countof(exe));
    const auto symbols = fs::path(exe).parent_path().string();
    SymSetOptions(SYMOPT_DEFERRED_LOADS | SYMOPT_FAIL_CRITICAL_ERRORS | SYMOPT_NO_PROMPTS);
    SymInitialize(process, symbols.c_str(), TRUE);
    CONTEXT context = *exception->ContextRecord;
    STACKFRAME64 frame{};
    frame.AddrPC = {context.Rip, AddrModeFlat};
    frame.AddrStack = {context.Rsp, AddrModeFlat};
    frame.AddrFrame = {context.Rbp, AddrModeFlat};
    std::cerr << "FAIL native exception 0x" << std::hex << exception->ExceptionRecord->ExceptionCode << '\n';
    for (int i = 0; i < 24 && StackWalk64(IMAGE_FILE_MACHINE_AMD64, process, GetCurrentThread(),
        &frame, &context, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr); ++i) {
      char buffer[sizeof(SYMBOL_INFO) + MAX_SYM_NAME]{};
      auto symbol = reinterpret_cast<SYMBOL_INFO*>(buffer);
      symbol->SizeOfStruct = sizeof(SYMBOL_INFO); symbol->MaxNameLen = MAX_SYM_NAME;
      DWORD64 displacement = 0;
      if (SymFromAddr(process, frame.AddrPC.Offset, &displacement, symbol))
        std::cerr << "  " << symbol->Name << "+0x" << displacement << '\n';
      else std::cerr << "  0x" << frame.AddrPC.Offset << '\n';
    }
    SymCleanup(process);
    return EXCEPTION_EXECUTE_HANDLER;
  });
  Gdiplus::GdiplusStartupInput input; ULONG_PTR token = 0;
  Gdiplus::GdiplusStartup(&token, &input, nullptr);
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
  _Module.Init(nullptr, GetModuleHandle(nullptr));
  int result;
  try { result = Run(fs::canonical(argv[1])); }
  catch (const std::exception& e) { std::cerr << "FAIL " << e.what() << '\n'; result = 1; }
  _Module.Term(); CoUninitialize(); Gdiplus::GdiplusShutdown(token);
  return result;
}
