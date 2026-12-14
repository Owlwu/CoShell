#pragma once
#include <bcrypt.h>
#include <sstream>
namespace installed {
bool active = false;
fs::path root;
void detect() {
  wchar_t exe[32768]{};
  auto pf = folder(FOLDERID_ProgramFiles);
  auto local = folder(FOLDERID_LocalAppData);
  if (pf.empty() || local.empty() || !GetModuleFileNameW(nullptr, exe, ARRAYSIZE(exe)))
    return;
  auto expected = fs::path(pf) / L"CoShell" / L"CoShell.exe";
  active = !_wcsicmp(expected.c_str(), exe);
  root = fs::path(local) / (active ? L"CoShell.Installed" : L"CoShell");
}
// The installer checks the same SHA-256 stream before deleting a profile file.
string digest(const string &data) {
  BYTE hash[32]{};
  BCRYPT_ALG_HANDLE provider{};
  if (data.size() > ULONG_MAX ||
      BCryptOpenAlgorithmProvider(&provider, BCRYPT_SHA256_ALGORITHM, nullptr, 0))
    return {};
  auto status =
      BCryptHash(provider, nullptr, 0, reinterpret_cast<PUCHAR>(const_cast<char *>(data.data())),
                 ULONG(data.size()), hash, sizeof(hash));
  BCryptCloseAlgorithmProvider(provider, 0);
  if (status)
    return {};
  string result;
  for (auto b : hash) {
    result += "0123456789abcdef"[b >> 4];
    result += "0123456789abcdef"[b & 15];
  }
  return result;
}
fs::path stamp(const fs::path &file) { return file.wstring() + L":CoShell.SHA256"; }
bool writeFile(const fs::path &file, const string &data, bool track) {
  auto dir = file.parent_path();
  error_code ec;
  fs::create_directories(dir, ec);
  if (ec || (track && (GetFileAttributesW(dir.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT)))
    return false;
  DWORD flags = MOVEFILE_WRITE_THROUGH;
  if (!track || GetFileAttributesW(file.c_str()) != INVALID_FILE_ATTRIBUTES) {
    if (track) {
      if (GetFileAttributesW(file.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT)
        return false;
      ifstream marker(stamp(file), ios::binary), old(file, ios::binary);
      string saved;
      if (!(marker >> saved) || saved.size() != 64 || !old ||
          saved != digest(string(istreambuf_iterator<char>(old), {})))
        return false;
    }
    flags |= MOVEFILE_REPLACE_EXISTING;
  }
  wchar_t tmp[MAX_PATH]{};
  if (!GetTempFileNameW(dir.c_str(), L"csh", 0, tmp))
    return false;
  ofstream out(tmp, ios::binary);
  out << data;
  out.close();
  bool ok = bool(out);
  if (ok && track) {
    auto hash = digest(data);
    ofstream mark(stamp(tmp), ios::binary);
    mark << hash;
    mark.close();
    ok = mark && !hash.empty();
  }
  if (ok && MoveFileExW(tmp, file.c_str(), flags))
    return true;
  DeleteFileW(tmp);
  return false;
}
bool save(const fs::path &file, const string &data) {
  return !file.empty() && writeFile(file, data, active && file.parent_path() == root);
}
} // namespace installed
