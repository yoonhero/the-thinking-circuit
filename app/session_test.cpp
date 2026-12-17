// A syntactically valid but damaged profile must not replace the player's session.
#include "session.hpp"
#include "test_directory.hpp"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>
#ifdef _WIN32
#include <windows.h>
#endif

using namespace nnc;
using Json = nlohmann::json;
namespace {
void require(bool ok, const std::string& what) {
  if (!ok) throw std::runtime_error(what);
}

void check_profile(const std::filesystem::path& root) {
  Session original;
  original.start(puzzle_for("1-1"), 1100, 656);
  const auto& g = original.history.now();
  original.history.apply(connect(g, {io_node(g, "x"), Side::Out, 0}, {io_node(g, "y"), Side::In, 0}));
  original.inspect();
  original.library.push_back({"전선", "1-1", original.history.now(), original.next_definition++, 1});
  original.camera = {-700, 9.5, 1.8};
  std::string error;
  require(write_session(root, original, false, error), "write fixture");
  const auto file = root / "campaign.json";
  const auto good = Json::parse(std::ifstream(file));
  Session loaded;
  require(read_session(root, loaded, false, error) && loaded.passed() && loaded.library == original.library &&
              loaded.camera.x == -700 && loaded.camera.y == 9.5, "valid campaign");

#ifdef _WIN32
  // A backup or sync program can temporarily prevent Windows from replacing a file.
  auto handle = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
  require(handle != INVALID_HANDLE_VALUE, "lock fixture");
  loaded.camera.x = 20;
  const bool saved = write_session(root, loaded, false, error);
  CloseHandle(handle);
  require(!saved && Json::parse(std::ifstream(file)) == good, "locked campaign was replaced");
  for (const auto& entry : std::filesystem::directory_iterator(root))
    require(entry.path() == file, "failed save left a temporary file");
  require(write_session(root, loaded, false, error) && Json::parse(std::ifstream(file)) != good,
          "failed to save after releasing the lock");
#endif

  auto reject = [&](const std::string& path, Json value) {
    auto damaged = good;
    damaged.at(Json::json_pointer(path)) = std::move(value);
    std::ofstream(file) << damaged;
    loaded.library_id = "keep";
    require(!read_session(root, loaded, false, error), "accepted damaged " + path);
    require(loaded.library_id == "keep" && loaded.passed() && loaded.library == original.library &&
                Json::parse(std::ifstream(file)) == damaged, "replaced player data for " + path);
  };
  const std::string slot = "/books/1-1/slots/0/";
  reject("/library", nullptr);
  reject("/library", Json::object());
  reject("/nextDefinition", 0);
  reject("/books/1-1/last", 0.5);
  reject(slot + "graph/edges", nullptr);
  reject(slot + "graph/edges/0/6", nullptr);
  reject(slot + "graph/next/0", -2);
  reject(slot + "graph/next/1", 3.5);
  reject(slot + "graph/nodes/0/0", 4294967297ULL);
  reject(slot + "checked/nodes/0/1", 0.5);
  reject(slot + "camera/0", 1e10);
  reject(slot + "graph/nodes/0/4", -1e40);

  const auto piece = add_node({}, Kind::Relu, 25, 55).graph;
  auto clip = Json::parse(encode_selection(piece, "회로"));
  require(decode_selection(clip.dump()).has_value(), "valid clipboard");
  clip["selection"]["edges"] = nullptr;
  require(!decode_selection(clip.dump()), "accepted damaged clipboard");
}
}  // namespace

int main() try {
  const auto root = test_directory();
  check_profile(root / u8"게임 저장");
  std::filesystem::remove_all(root);
  std::cout << "Campaign and clipboard validation passed.\n";
  return 0;
} catch (const std::exception& e) {
  std::cerr << e.what() << '\n';
  return 1;
}
