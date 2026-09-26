#pragma once
#include <dwrite_3.h>
#include <wrl/client.h>
#include <filesystem>
#include <vector>
#include <string>
#include <algorithm>
#include <cwctype>

namespace weasel::fonts {
using Microsoft::WRL::ComPtr;
namespace fs = std::filesystem;

inline const fs::path& Directory() {
  // TSF is loaded in other applications and does not link the server utilities.
  static const fs::path directory = [] {
    wchar_t value[32768] = {};
    DWORD length = GetEnvironmentVariableW(L"WEASEL_TEST_USER_DIR", value, _countof(value));
    if (length && length < _countof(value) && fs::path(value).is_absolute())
      return fs::path(value) / L"fonts";
    DWORD bytes = sizeof(value);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Rime\\Weasel", L"RimeUserDir",
                     RRF_RT_REG_SZ, nullptr, value, &bytes) == ERROR_SUCCESS && value[0])
      return fs::path(value) / L"fonts";
    ExpandEnvironmentStringsW(L"%APPDATA%\\Rime", value, _countof(value));
    return fs::path(value) / L"fonts";
  }();
  return directory;
}

inline bool IsFontFile(const fs::path& path) {
  auto extension = path.extension().wstring();
  std::transform(extension.begin(), extension.end(), extension.begin(), towlower);
  return extension == L".ttf" || extension == L".otf" || extension == L".ttc";
}

inline std::vector<fs::path> Files(const fs::path& directory) {
  std::vector<fs::path> files;
  std::error_code error;
  fs::directory_iterator it(directory, error), end;
  for (; !error && it != end; it.increment(error)) {
    if (it->is_regular_file(error) && !it->is_symlink(error) &&
        IsFontFile(it->path()) && it->file_size(error) <= 64 * 1024 * 1024)
      files.push_back(it->path());
  }
  std::sort(files.begin(), files.end());
  return files;
}

inline ComPtr<IDWriteFontCollection1> Collection(
    IDWriteFactory* factory, const std::vector<fs::path>& files) {
  ComPtr<IDWriteFactory3> factory3;
  ComPtr<IDWriteFontSetBuilder> builder;
  ComPtr<IDWriteFontSet> set;
  ComPtr<IDWriteFontCollection1> result;
  if (!factory || files.empty() ||
      FAILED(factory->QueryInterface(IID_PPV_ARGS(&factory3))) ||
      FAILED(factory3->CreateFontSetBuilder(&builder)))
    return result;
  for (const auto& path : files) {
    ComPtr<IDWriteFontFile> file;
    if (FAILED(factory->CreateFontFileReference(path.c_str(), nullptr, &file)))
      continue;
    BOOL supported = FALSE;
    DWRITE_FONT_FILE_TYPE type;
    DWRITE_FONT_FACE_TYPE face_type;
    UINT32 count = 0;
    if (FAILED(file->Analyze(&supported, &type, &face_type, &count)) || !supported)
      continue;
    for (UINT32 i = 0; i < count; ++i) {
      ComPtr<IDWriteFontFaceReference> face;
      if (SUCCEEDED(factory3->CreateFontFaceReference(
              file.Get(), i, DWRITE_FONT_SIMULATIONS_NONE, &face)))
        builder->AddFontFaceReference(face.Get());
    }
  }
  if (SUCCEEDED(builder->CreateFontSet(&set)) && set->GetFontCount())
    factory3->CreateFontCollectionFromFontSet(set.Get(), &result);
  return result;
}

inline std::vector<std::wstring> Families(IDWriteFontCollection* collection) {
  std::vector<std::wstring> names;
  if (!collection) return names;
  for (UINT32 i = 0; i < collection->GetFontFamilyCount(); ++i) {
    ComPtr<IDWriteFontFamily> family;
    ComPtr<IDWriteLocalizedStrings> strings;
    if (FAILED(collection->GetFontFamily(i, &family)) ||
        FAILED(family->GetFamilyNames(&strings))) continue;
    UINT32 index = 0, length = 0;
    BOOL found = FALSE;
    for (auto locale : {L"zh-hk", L"zh-tw", L"en-us"}) {
      strings->FindLocaleName(locale, &index, &found);
      if (found) break;
    }
    if (!found) index = 0;
    if (FAILED(strings->GetStringLength(index, &length))) continue;
    std::wstring name(length + 1, L'\0');
    if (SUCCEEDED(strings->GetString(index, name.data(), length + 1))) {
      name.resize(length);
      names.push_back(std::move(name));
    }
  }
  return names;
}
}  // namespace weasel::fonts
