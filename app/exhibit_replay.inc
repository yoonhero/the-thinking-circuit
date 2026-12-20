// Native SDL input, Metal presentation and the production save path. A new
// directory is mandatory so this journey cannot touch a player's campaign.
void exhibit_replay(const std::string& path, bool film) {
  namespace fs = std::filesystem;
  fs::path root(path);
  require(!path.empty() && fs::create_directories(root), "Give --state-dir a new directory");
  Editor a;
  a.gallery = true;
  a.directory = root / "profile";
  a.s.start(campaign().front(), a.w, a.h - kHeaderHeight);
  a.s.settings.language = Language::Korean;
  require(a.open_profile().empty() && !a.has_session, "Not a fresh profile");
  require(a.save(true), "Could not save language");
  a.open_intro(Intro::Lobby);
  a.open_intro(Intro::Map);
  std::unique_ptr<Draw> draw(Draw::offscreen(a.w, a.h, 2));
  auto still = [&](std::string label, Uint64 at, bool clean) {
    @autoreleasepool {
      a.clean_shot = clean;
      require(draw->acquire(), "Acquire failed");
      a.render(*draw, at);
      if (!label.empty()) draw->save_next((root / (label + ".bmp")).string());
      draw->present({});
      a.clean_shot = false;
      check_background();
    }
  };
  auto check_output = [&](const Editor& e, std::array<int, 3> expected) {
    const auto& p = e.s.puzzle;
    auto tr = evaluate(e.graph(), p.cases.at(e.s.sample).inputs);
    int i = 0;
    printf("%s case %d", p.id.c_str(), e.s.sample + 1);
    for (auto& name : p.output_names) {
      auto got = tr.output.at(name);
      require(got == expected[i++], "Wrong output " + name);
      printf(" %s=%g", name.c_str(), *got);
    }
    puts("");
  };
  auto settle = [&] { still("", SDL_GetTicksNS() + 2000000000ULL, false); };
  still("map", SDL_GetTicksNS() + 1200000000ULL, false);
  auto scene = [&](std::string id, std::array<int, 3> before, std::array<int, 3> after) {
    click_control(a, "open-" + id);
    require(!a.intro && a.s.puzzle.id == id, "Could not enter " + id);
    settle();
    pointer(a, SDL_EVENT_MOUSE_MOTION, {10, 110});
    check_output(a, before);
    still(id + "-start", SDL_GetTicksNS(), false);
    still(id + "-before", SDL_GetTicksNS(), true);
    auto sequence = [&](int start, int stop, Uint64 origin) {
      if (film)
        for (int i = start; i < stop; ++i) {
          char name[32];
          snprintf(name, sizeof name, "-%03d", i);
          still(id + name, origin + (i - start) * 1000000000ULL / 30, true);
        }
    };
    sequence(0, 24, SDL_GetTicksNS());
    click_control(a, "pixel-7");
    pointer(a, SDL_EVENT_MOUSE_MOTION, {10, 110});
    require(a.s.sample == 5 && a.cascade && !a.s.verdict, "Live case did not propagate");
    check_output(a, after);
    auto t = a.guide_started;
    sequence(24, 60, t);
    still(id + "-after", t + 1200000000ULL, true);
    key(a, SDLK_SPACE);
    require(a.s.passed() && a.s.verdict->passed == 6 && a.last_check, "Check failed");
    t = *a.last_check * 1000000ULL;
    sequence(60, 69, t);
    still(id + "-flow", t + 280000000ULL, true);
    sequence(69, 78, t + 300000000ULL);
    still(id + "-pass", t + 600000000ULL, true);
    sequence(78, 120, t + 600000000ULL);
    still(id + "-full", t + 2100000000ULL, false);
    require(a.save(), "Save failed");
    click_control(a, "ex-map");
    settle();
    require(a.intro && a.intro->view == Intro::Map, "No map");
  };
  scene("S-1", {11, 1, 1}, {10, 0, 0});
  scene("S-2", {8, 0, 1}, {0, 0, 1});
  click_control(a, "open-S-1");
  settle();
  require(a.s.sample == 5 && a.s.passed(), "Lost first result on map");
  check_output(a, {10, 0, 0});
  click_control(a, "ex-pair");
  check_output(a, {10, 0, 1});
  still("S-1-equal-count", SDL_GetTicksNS() + 1400000000ULL, false);
  click_control(a, "case-5");
  click_control(a, "ex-next");
  settle();
  require(a.s.sample == 5 && a.s.passed(), "Lost second result on shortcut");
  check_output(a, {0, 0, 1});
  click_control(a, "pixel-7");
  click_control(a, "pixel-14");
  require(!a.s.passed(), "Stale pass after pixel change");
  check_output(a, {8, 1, 1});
  still("S-2-noise", SDL_GetTicksNS() + 1500000000ULL, false);
  key(a, SDLK_SPACE);
  require(a.s.passed(), "Noise case failed");
  click_control(a, "lobby");
  require(a.intro && a.intro->view == Intro::Lobby, "No lobby");

  Editor b;
  b.w = 1100;
  b.h = 720;
  b.gallery = true;
  b.directory = a.directory;
  b.s.start(campaign().front(), b.w, b.h - kHeaderHeight);
  require(b.open_profile().empty() && b.has_session, "Reopen failed");
  b.open_intro(Intro::Lobby);
  click_control(b, "intro-go");
  require(!b.intro && b.s.puzzle.id == "S-2" && b.s.passed(), "Continue on wrong board");
  check_output(b, {8, 1, 1});
  draw->resize_target(2200, 1440, 2);
  b.finish_board_entry();
  auto bounds = b.circuit_bounds(b.graph());
  require(
      bounds.x >= 0 && bounds.x + bounds.w <= b.w && bounds.y >= kHeaderHeight && bounds.y + bounds.h <= b.h - 96,
      "Restored board clips controls or results");
  frame(b, *draw, (root / "small-restored.bmp").string());
  click_control(b, "ex-map");
  click_control(b, "open-S-1");
  require(!b.intro && b.s.passed() && b.s.sample == 5, "Reopen lost first sheet");
  check_output(b, {10, 0, 0});
  click_control(b, "pixel-7");
  check_output(b, {11, 1, 1});
  key(b, SDLK_SPACE);
  require(b.s.passed(), "Second check failed");
  // Delete the Flood chip for a real waiting result. Undo must restore all six wires.
  auto gate = b.graph().find(6);
  require(gate && gate->circuit, "Missing Flood chip");
  click(b, b.screen(anchor(*gate)));
  key(b, SDLK_DELETE);
  require(!b.graph().find(6), "Cannot remove chip");
  key(b, SDLK_SPACE);
  require(b.s.verdict && !b.s.passed() && b.s.verdict->cases[b.s.sample].waiting, "Missing chip still passed");
  key(b, SDLK_Z, SDL_KMOD_GUI);
  require(b.graph().find(6), "Undo lost the chip");
  key(b, SDLK_SPACE);
  require(b.s.passed(), "Restored board failed");
  click_control(b, "ex-reset");
  require(!b.s.verdict && b.s.sample == 0, "Reset failed");
  check_output(b, {11, 1, 1});
  printf("Gallery OK, 1440x900 + 1100x720 @2x · SDL events · Metal · zero windows\n");
}
