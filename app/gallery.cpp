#include <algorithm>
#include <cmath>

#include "editor.hpp"
#include "exhibits.hpp"
#include "intro_art.hpp"

namespace nnc {
namespace {
using namespace intro_art;
constexpr float pitch_px = 54;
Pt pixel(int i) { return {106 + (i % 3 - 1) * pitch_px, (i / 3 - 2) * pitch_px}; }
void matrix(Draw& d, Pt p, float unit, exhibit::Rows r, Color on, Color off, bool highlight = false) {
  for (int i = 0; i < 15; ++i) {
    float x = p.x + (i % 3 - 1) * unit, y = p.y + (i / 3 - 2) * unit;
    d.round_rect(x - unit * .43f, y - unit * .43f, unit * .86f, unit * .86f, unit * .17f,
                 highlight && i == 7  ? fade(rust, on.a)
                 : exhibit::lit(r, i) ? on
                                      : off);
  }
}
void readout(Draw& d, Pt p, std::string text, Color color, Font font, float scale = 1) {
  const auto half = d.text_width(text, font) * scale / 2 + 4;
  d.rect(p.x - half, p.y - 12 * scale, 2 * half, 24 * scale, kBoard);
  d.centered(text, p, font, color, scale);
}
}  // namespace
void Editor::gallery_controls() {
  for (auto id : {"S-1", "S-2"}) {
    auto& p = exhibit::level(id);
    intro_button({p.id == "S-1" ? -235.f : 235.f, 0}, 420, 376, "open-" + p.id, p.title(s.settings.language));
  }
  intro_button({-398, 271}, 168, 46, "intro-back",
               intro->from_board ? s.text("Back to board", "작업대로") : s.text("Main menu", "시작 화면"));
  intro_button({411, 271}, 120, 46, "settings", s.text("Settings", "설정"));
}
void Editor::draw_gallery(Draw& d, float opacity, const std::vector<Control>& buttons) {
  const auto z = intro_scale();
  const Color strong = fade(ink, opacity), soft = fade(grey, opacity), rule = fade(hair, opacity);
  d.transform(w / 2.f, h / 2.f, z);
  left(d, -445, -264, "THE THINKING CIRCUIT", Font::Constant, strong);
  d.centered(s.text("Pixel lab", "픽셀 실험실"), {0, -264}, Font::Title, strong, 1.23f);
  d.centered("03 × 05", {405, -264}, Font::Mono, fade(green, opacity));
  d.rect(-445, -230, 890, 1, rule);
  d.rect(-445, 230, 890, 1, rule);
  for (auto& c : buttons) {
    auto pt = c.box.center();
    Pt p{(pt.x - w / 2.f) / z, (pt.y - h / 2.f) / z};
    const bool hot = intro && intro->view == Intro::Map && intro_hot(c);
    const auto tone = hot ? fade(green, opacity) : strong;
    if (!c.id.starts_with("open-")) {
      d.centered(c.label, p, Font::Goal, tone);
      if (hot) d.frame(p.x - 66, p.y - 20, 132, 40, 1.5f, tone, 9);
      continue;
    }
    const bool link = c.id == "open-S-1";
    if (hot) d.round_rect(p.x - 210, -194, 420, 388, 16, fade(kGuidePaper, opacity));
    const auto id = c.id.substr(5);
    auto label = id + (s.cleared(id)          ? s.text("  /  Passed", "  /  통과")
                       : s.books.contains(id) ? s.text("  /  Resume", "  /  이어하기")
                                              : "");
    d.centered(label, {p.x, -163}, Font::Mono, fade(green, opacity));
    matrix(d, {p.x, -52}, 31, link ? exhibit::bridge : exhibit::glyphs[8], tone, rule, true);
    d.centered(link ? s.text("Break the bridge. Still one piece?", "가운데를 끊어도 한 덩어리일까?")
                    : s.text("Erase one dot. Still an eight?", "한 점을 지워도 8로 읽을까?"),
               {p.x, 68}, Font::Goal, soft);
    d.round_rect(p.x - 139, 105, 278, 56, 9, tone);
    d.centered(c.label, {p.x - 16, 133}, Font::Title, fade(paper, opacity));
    forward_arrow(d, {p.x + 106, 133}, .95f, fade(paper, opacity));
  }
  d.transform(0, 0, 1);
}
void Editor::exhibit_controls() {
  auto button = [&](float x, float width, std::string id, std::string label) {
    controls.push_back({{x, kHeaderCenter - 17, width, 34}, id, label});
  };
  button(56, 104, "ex-map", s.text("Exhibits", "과제 지도"));
  if (playback) return;
  button(w - 507, 96, "ex-reset", s.text("Reset", "처음부터"));
  button(w - 402, 102, "ex-pair", s.text("Compare", "비교 입력"));
  button(w - 291, 120, "ex-next",
         s.puzzle.id == "S-1" ? s.text("Read digits →", "숫자 읽기 →") : s.text("Bridge →", "다리 실험 →"));
  if (armed || draft || paste || !s.folded.empty() || editing) return;
  auto bits = exhibit::rows(s.puzzle.cases[s.sample]);
  const float side = pitch_px * s.camera.z;
  for (int i = 0; i < 15; ++i) {
    auto p = screen(pixel(i));
    if (p.y - side / 2 < kHeaderHeight || p.y + side / 2 > h - 100) continue;
    std::string label = s.text("Row ", "행 ") + std::to_string(1 + i / 3) + s.text(", column ", ", 열 ") +
                        std::to_string(1 + i % 3) +
                        (exhibit::lit(bits, i) ? s.text(", on", ", 켜짐") : s.text(", off", ", 꺼짐"));
    controls.push_back({{p.x - side / 2, p.y - side / 2, side, side}, "pixel-" + std::to_string(i), label});
  }
}
void Editor::change_pixels(int index) {
  if (index < 0 || index >= 15 || armed || draft || paste || editing || !s.folded.empty()) return;
  auto& cases = s.puzzle.cases;
  auto r = exhibit::rows(cases[s.sample]);
  r[index / 3] ^= 4 >> (index % 3);
  cases.back() = exhibit::example(s.puzzle.id, r);
  // The live sixth example changed. Never show a pass earned on another bitmap.
  s.checked.reset();
  s.verdict.reset();
  last_check.reset();
  cascade.reset();
  sample(int(cases.size()) - 1);
  show_input_flow();
  sound("plug");
}
void Editor::draw_exhibit_header(Draw& d) {
  bool link = s.puzzle.id == "S-1";
  const auto& p = s.puzzle;
  const std::string title = p.id + "   " + p.title(s.settings.language);
  auto message =
      link
          ? s.text("Toggle the middle pixel. Is the ink connected?", "가운데 칸을 눌러 연결이 끊기는지 보세요.")
          : s.text("Erase the middle pixel of 8. Try another dot.", "8의 가운데를 지운 뒤 다른 칸도 바꿔 보세요.");
  const float available = w - 705.f;
  float scale =
      std::min(1.f, available / (d.text_width(title, Font::Goal) + 24 + d.text_width(message, Font::Body)));
  left(d, 186, kHeaderCenter, title, Font::Goal, kInk, scale);
  left(d, 186 + (d.text_width(title, Font::Goal) + 24) * scale, kHeaderCenter, message, Font::Body, kTeal, scale);
}
void Editor::draw_exhibit(Draw& d, const Trace& tr) {
  const bool link = s.puzzle.id == "S-1";
  const auto& g = graph();
  const auto bits = exhibit::rows(s.puzzle.cases[s.sample]);
  d.transform(s.camera.x, s.camera.y + kHeaderHeight, s.camera.z);
  readout(d, {106, -181}, s.text("PIXELS", "입력 픽셀"), kInk, Font::Goal, 1.08f);
  for (int i = 0; i < 15; ++i) {
    auto p = pixel(i);
    const bool on = exhibit::lit(bits, i);
    const bool hot = !clean_shot && !crop && std::any_of(controls.begin(), controls.end(), [&](const Control& c) {
      return c.id == "pixel-" + std::to_string(i) && (c.box.has(mouse) || (keyboard_focus && focus == c.id));
    });
    d.round_rect(p.x - 23, p.y - 23, 46, 46, 8, on ? (i == 7 ? kVermilion : kInk) : Color{.865f, .861f, .812f});
    if (hot || (i == 7 && !on)) d.frame(p.x - 25, p.y - 25, 50, 50, 2.5f, hot ? kTeal : kVermilion, 10);
  }
  readout(d, {106, 174}, "4    2    1", kMute, Font::Constant);

  // Read the values at the second chip's actual input wires, including after rewiring.
  const Node* first = g.find(6);
  const Node* second = g.find(7);
  if (first && first->circuit && second && second->circuit && input_count(*second) == (link ? 6 : 10) &&
      second->x - first->x > 315) {
    const float mid = (first->x + second->x) / 2, y = second->y;
    auto value = [&](int i) -> std::optional<double> {
      if (auto e = g.edge_into({second->id, Side::In, i}); e && tr.wire.contains(e->id)) return tr.wire.at(e->id);
      return {};
    };
    auto out = tr.output.find("Digit");
    readout(d, {mid, y - (link ? 164 : 221)},
            link ? s.text("Reached", "첫 점에서 도달") : s.text("Pixel errors", "다른 칸 수"), kTeal, Font::Goal);
    for (int i = 0; i < (link ? 6 : 10); ++i) {
      auto v = value(i);
      auto yy = y + chip_port_y(link ? 6 : 10, i);
      const bool win = !link && out != tr.output.end() && out->second == i;
      d.round_rect(mid - 51, yy - 15, 102, 30, 6, win ? kTeal : kBoard);
      if (link && i > 0 && v && *v >= 0 && *v <= 7 && std::floor(*v) == *v) {
        for (int j = 0; j < 3; ++j)
          d.round_rect(mid - 32 + j * 23, yy - 9, 18, 18, 4, int(*v) & (4 >> j) ? kTeal : kFaint);
      } else {
        d.centered(link ? (i ? "r" + std::to_string(i) : "N") : std::to_string(i), {mid - 24, yy}, Font::Constant,
                   win ? kPaper : kMute);
        d.centered(v ? number(*v) : "–", {mid + 19, yy}, Font::Constant, win ? kPaper : kInk);
      }
    }
  }
  for (int i = 0; i < 3; ++i) {
    const auto& name = s.puzzle.output_names[i];
    const auto* n = g.find(io_node(g, name));
    if (!n) continue;
    const char* names[] = {s.text("Count", "켜진 칸"), s.text("Odd", "홀수"), s.text("Connected", "한 덩어리")};
    const char* digit[] = {s.text("Digit", "읽은 숫자"), s.text("Errors", "다른 칸"),
                           s.text("Margin", "2위와 차이")};
    auto p = anchor(*n);
    readout(d, {p.x + 99, p.y}, link ? names[i] : digit[i], kTeal, Font::Goal);
    auto it = tr.output.find(name);
    if (!link && i == 0 && it != tr.output.end() && it->second && *it->second >= 0 && *it->second <= 9 &&
        std::floor(*it->second) == *it->second)
      matrix(d, {p.x + 99, p.y - 73}, 17, exhibit::glyphs[int(*it->second)], kTeal, kFaint);
  }
  d.transform(0, 0, 1);
}
}  // namespace nnc
