// Exercise the actual AppKit targets, editor transaction, evaluation and file round trip without a window.
#import "composer.hpp"
#include "editor.hpp"
#include "platform_cocoa.hpp"
#include <cstdio>
#include <fstream>
#include <stdexcept>

using namespace nnc;
static void check(bool ok, const char* why) {
  if (!ok)
    throw std::runtime_error(why);
}
static NSControl* findControl(NSView* root, NSString* id, NSInteger tag = -1) {
  if ([root isKindOfClass:NSControl.class] && [root.identifier isEqual:id] && (tag < 0 || root.tag == tag))
    return (NSControl*)root;
  for (NSView* child in root.subviews)
    if (auto* found = findControl(child, id, tag))
      return found;
  return nil;
}
static NNCComposer* surface(NSView* host) {
  auto c = host.subviews.lastObject.subviews.lastObject;
  check([c isKindOfClass:NNCComposer.class], "Composer missing");
  return (NNCComposer*)c;
}
static void press(NSView* host, NSString* id, NSInteger tag = -1) {
  NSControl* c = findControl(host, id, tag);
  check(c && c.enabled, "No enabled control");
  [c sendAction:c.action to:c.target];
}
static NSTextField* edit(NSView* host, NSString* id, NSString* text, NSInteger tag = -1) {
  auto f = (NSTextField*)findControl(host, id, tag);
  check([f isKindOfClass:NSTextField.class], "Missing text field");
  [f.delegate
      controlTextDidBeginEditing:[NSNotification notificationWithName:NSControlTextDidBeginEditingNotification
                                                               object:f]];
  f.stringValue = text;
  [f.delegate controlTextDidChange:[NSNotification notificationWithName:NSControlTextDidChangeNotification
                                                                 object:f]];
  return f;
}
static void endEdit(NSTextField* f) {
  [f.delegate
      controlTextDidEndEditing:[NSNotification notificationWithName:NSControlTextDidEndEditingNotification
                                                             object:f]];
}
static void screenshot(NSView* view, const std::filesystem::path& directory, const char* name) {
  if (directory.empty())
    return;
  [view layoutSubtreeIfNeeded];
  auto rep = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
  [view cacheDisplayInRect:view.bounds toBitmapImageRep:rep];
  auto bytes = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
  check([bytes writeToFile:ns((directory / name).string()) atomically:YES], "Could not save native snapshot");
}
static std::vector<uint8_t> grayscale(NSView* paper, NSRect rect, NSInteger* pixelWidth = nullptr) {
  auto rep = [paper bitmapImageRepForCachingDisplayInRect:rect];
  [paper cacheDisplayInRect:rect toBitmapImageRep:rep];
  if (pixelWidth)
    *pixelWidth = rep.pixelsWide;
  std::vector<uint8_t> pixels;
  for (NSInteger y = 0; y < rep.pixelsHigh; ++y)
    for (NSInteger x = 0; x < rep.pixelsWide; ++x) {
      auto c = [[rep colorAtX:x y:y] colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
      pixels.push_back(std::lround((c.redComponent + c.greenComponent + c.blueComponent) * 85));
    }
  return pixels;
}
static void checkStraightTrace(NSView* paper, NSRect strip) {
  NSInteger width;
  auto pixels = grayscale(paper, strip, &width);
  auto height = NSInteger(pixels.size()) / width;
  NSInteger reliefColumns = 0;
  for (NSInteger x = 0; x < width; ++x) {
    auto bg = (pixels[x] + pixels[(height - 1) * width + x]) / 2;
    if (bg > 50) continue;  // The package bevel intersects the horizontal lead.
    int floor = 255, lip = 0;
    for (NSInteger y = 0; y < height; ++y) {
      int v = pixels[y * width + x];
      floor = std::min(floor, v);
      lip = std::max(lip, v);
    }
    // Measure the core of the cut; its faint shoulder blends into the graphite face.
    NSInteger first = height, last = -1;
    for (NSInteger y = 0; y < height; ++y) {
      int v = pixels[y * width + x];
      if (bg - v < std::max(5, (bg - floor) / 2) && v - bg < std::max(5, (lip - bg) / 2)) continue;
      CGFloat offset = ((y + .5) / height - .5) * NSHeight(strip);
      check(std::abs(offset) < 1.85, "Channel misses the port or contains a second terminal");
      first = std::min(first, y);
      last = y;
    }
    auto footprint = (last - first + 1) * NSHeight(strip) / height;
    check(footprint >= 1.5 && footprint <= 3., "Missing or incorrectly scaled 2pt port channel");
    check(lip < 145, "Circuit reads as bright paint on the package");
    if (floor <= bg - 5 && lip >= bg + 8) ++reliefColumns;
  }
  check(reliefColumns > width / 2, "Straight channel lacks a recessed floor and a catching edge");
}
static void checkPortAlignment(NSView* composer, const Graph& graph) {
  for (auto& n : graph.nodes) {
    if (n.kind != Kind::Input && n.kind != Kind::Output)
      continue;
    auto pin = findControl(composer, @"pin", n.id);
    check(pin != nil, "Missing actual public pin control");
    // After the specified 16pt external lead, sample the first 8pt inside the silhouette.
    CGFloat x = n.kind == Kind::Input ? NSMaxX(pin.frame) + 17 : NSMinX(pin.frame) - 25;
    checkStraightTrace(pin.superview, NSMakeRect(x, NSMidY(pin.frame) - 4, 8, 8));
  }
}
static NSControl* checkCenteredName(NNCComposer* composer) {
  auto name = findControl(composer, @"circuit-name");
  check(name != nil, "Missing inline package name");
  auto paper = name.superview;
  auto slot = name.frame;
  auto bodyCenter = [composer flightOriginIn:paper];
  check(std::abs(NSMidX(slot) - bodyCenter.x) <= .5 && std::abs(NSMidY(slot) - bodyCenter.y) <= .5 &&
            name.alignment == NSTextAlignmentCenter,
        "Editable name is not centered in its chip");
  name.hidden = YES;  // Inspect the artwork behind the editable text and caret.
  NSInteger width;
  auto behindText = grayscale(paper, NSInsetRect(slot, 3, 2), &width);
  name.hidden = NO;
  for (size_t row = 0; row < behindText.size(); row += width) {
    for (NSInteger x = 0; x < width; ++x) {
      double face = std::lerp(double(behindText[row]), double(behindText[row + width - 1]),
                              double(x) / (width - 1));
      check(std::abs(behindText[row + x] - face) <= 8, "Schematic crosses the name field");
    }
  }
  return name;
}
static std::vector<uint8_t> packageInk(NNCComposer* composer) {
  auto name = checkCenteredName(composer);
  auto center = [composer flightOriginIn:name.superview];
  name.hidden = YES;
  auto pixels = grayscale(name.superview, NSMakeRect(center.x - 90, center.y - 50, 180, 100));
  name.hidden = NO;
  return pixels;
}
static void checkPassThroughInk(const std::filesystem::path& shots) {
  CircuitDraft draft;
  draft.name = "입력 신호를 그대로 전달하는 직결 회로";
  auto in = add_node(draft.graph, Kind::Input, 120, 240, "x");
  auto out = add_node(in.graph, Kind::Output, 880, 510, "y");
  CircuitDraft unwired = draft;
  unwired.graph = out.graph;
  draft.graph = connect(out.graph, {in.id, Side::Out, 0}, {out.id, Side::In, 0}).graph;
  auto centerStrip = [&](CircuitDraft& d, bool wired) {
    auto composer = [[NNCComposer alloc] initWithFrame:NSMakeRect(0, 0, 900, 500) draft:d editing:NO language:Language::Korean
                                                 action:^(NSString*, NSString*) {}];
    auto name = checkCenteredName(composer);
    if (wired) {
      checkPortAlignment(composer, d.graph);
      screenshot(composer, shots, "long-name.png");
    }
    auto center = [composer flightOriginIn:name.superview];
    return grayscale(name.superview, NSMakeRect(center.x - 1, center.y - 55, 2, 110));
  };
  // The direct connection must actually travel around the name and across the center of the chip.
  auto connected = centerStrip(draft, true), disconnected = centerStrip(unwired, false);
  check(connected.size() == disconnected.size(), "Wiring changed the package dimensions");
  auto differs = std::mismatch(connected.begin(), connected.end(), disconnected.begin(),
                               [](int a, int b) { return std::abs(a - b) < 8; });
  check(differs.first != connected.end(), "Direct wire disappears behind the name");
}
// A temporary directory also isolates explicit failure injection from the user's game.
// The puzzle exposes lo before hi, while the adder for hi appears before the subtractor for lo.
static void checkWholeCircuit(Editor& a, NSView* host, const std::filesystem::path& shots) {
  a.s.start(sort2(), a.w, a.h - kHeaderHeight);
  auto g = a.graph();
  auto put = [&](Kind kind, double x, double y) {
    auto edit = add_node(g, kind, x, y);
    g = std::move(edit.graph);
    return edit.id;
  };
  auto subtract = put(Kind::Sub, 300, 270), rectify = put(Kind::Relu, 520, 270),
       upper = put(Kind::Add, 770, 400), lower = put(Kind::Sub, 770, 150);
  auto left = io_node(g, "a"), right = io_node(g, "b");
  auto wire = [&](NodeId src, NodeId dst, int slot) {
    g = connect(g, {src, Side::Out, 0}, {dst, Side::In, slot}).graph;
  };
  wire(left, subtract, 0);
  wire(right, subtract, 1);
  wire(subtract, rectify, 0);
  wire(right, upper, 0);
  wire(rectify, upper, 1);
  wire(upper, io_node(g, "hi"), 0);
  wire(left, lower, 0);
  wire(rectify, lower, 1);
  wire(lower, io_node(g, "lo"), 0);
  a.apply(g);
  a.inspect();
  check(a.s.passed(), "Whole puzzle fixture");
  a.action("check");
  auto composer = surface(host);
  check([findControl(host, @"circuit-name").stringValue isEqual:@"Sorter 1"],
        "Whole sorter name missing from the editable field");
  screenshot(composer, shots, "sorting-chip.png");
  auto detour = [[NNCPreview alloc] initWithFrame:NSMakeRect(0, 0, 600, 260)];
  detour->graph = g;
  detour->graph.edges[2].bends = {{420, 680, false}, {510, 680, false}};
  screenshot(detour, shots, "detour.png");
  auto margin = grayscale(detour, NSMakeRect(20, 250, 560, 10));
  auto turn = grayscale(detour, NSMakeRect(20, 236, 560, 14));
  check(*std::min_element(margin.begin(), margin.end()) > 200 &&
            *std::min_element(turn.begin(), turn.end()) < 180,
        "Saved circuit preview clipped the routed wire");
  checkPortAlignment(composer, g);
  auto originalInk = packageInk(composer);
  check(*std::max_element(originalInk.begin(), originalInk.end()) < 145,
        "Interior markings compete with the circuit name");
  CircuitDraft changed = *a.composer;
  // Keep all components, positions, ports and labels; reroute one internal input.
  auto input = PortRef{lower, Side::In, 1};
  changed.graph = disconnect(changed.graph, changed.graph.edge_into(input)->id).graph;
  auto rerouted = connect(changed.graph, {subtract, Side::Out, 0}, input);
  check(rerouted.ok(), "Invalid schematic rewiring fixture");
  changed.graph = std::move(rerouted.graph);
  auto alternate = [[NNCComposer alloc] initWithFrame:composer.frame draft:changed editing:NO language:Language::English
                                               action:^(NSString*, NSString*) {}];
  auto changedInk = packageInk(alternate);
  check(originalInk.size() == changedInk.size(), "Rewiring resized the package");
  size_t differences = 0;
  for (size_t i = 0; i < originalInk.size(); ++i)
    differences += std::abs(originalInk[i] - changedInk[i]) >= 8;
  check(differences >= 8, "Package illustration ignored a changed connection");
  // Inside the graph/revision view only the nested snapshot changes; its silhouette, ports and name match.
  auto nested = [[NNCPreview alloc] initWithFrame:NSMakeRect(0, 0, 360, 220)];
  Node inner;
  inner.kind = Kind::Circuit;
  inner.id = 1;
  inner.name = "비교 교환";
  inner.circuit = std::make_shared<Graph>(g);
  nested->graph.nodes.push_back(inner);
  screenshot(nested, shots, "nested-graph.png");
  NSRect face = NSMakeRect(98, 73, 164, 76);
  auto originalFace = grayscale(nested, face);
  nested->graph.nodes.front().circuit = std::make_shared<Graph>(changed.graph);
  [nested setNeedsDisplay:YES];
  auto changedFace = grayscale(nested, face);
  check(originalFace.size() == changedFace.size() && originalFace != changedFace,
        "Graph view lost a nested chip's engraved wiring");
  endEdit(edit(host, @"port-label", @"최솟값", io_node(g, "lo")));
  press(host, @"fold-toggle");
  press(host, @"save");
  check(a.page == Page::None && a.graph().nodes.size() == 5 && a.graph().nodes.back().circuit, "Whole fold");
  check(nnc::check(a.graph(), sort2()).pass && wire_cost(a.graph()) == wire_cost(g),
        "Whole fold changed slots or wire cost");
  Session restored;
  std::string error;
  check(read_session(a.directory, restored, false, error) && nnc::check(restored.history.now(), sort2()).pass,
        "Whole fold disk reload / shared input fanout");
  a.undo();
  check(a.graph() == g, "Whole fold undo");
  // Undo restores the expanded graph, while the last check still refers to the folded version.
  a.action("save-circuit");
  press(host, @"save");
  check(a.page == Page::None && a.s.library.back().name == "Circuit 1" && !a.saved_sorter(true),
        "Unchecked circuit was given the name of a verified sorter");
  a.inspect();
  a.action("save-circuit");
  press(host, @"save");
  check(a.page == Page::None && a.s.library.back().name == "Sorter 2" &&
            a.saved_sorter(true) == a.s.library.size() - 1,
        "Second verified sorter could not be saved with its suggested name");
}
// Two distinct definitions, adjacent placed chips, and a third unselected gate. Each upgrade
// fits the original puzzle on its own; the combined replacement initially exceeds its ReLU budget.
static void checkBatchRevision(Editor& a, NSView* host, const std::filesystem::path& shots) {
  a.s = Session{};
  a.s.start(sort2(), a.w, a.h - kHeaderHeight);
  auto g = a.graph();
  auto wire = [](Graph& graph, NodeId from, NodeId to, int slot = 0) {
    auto edit = connect(graph, {from, Side::Out, 0}, {to, Side::In, slot});
    check(edit.ok(), "Invalid batch fixture wire");
    graph = std::move(edit.graph);
  };
  auto put = [](Graph& graph, Kind kind, double x, double y, const std::string& name = "") {
    auto edit = add_node(graph, kind, x, y, name);
    graph = std::move(edit.graph);
    return edit.id;
  };
  auto makeChip = [&](Kind kind, const char* name, double x) {
    Graph inside;
    auto in = put(inside, Kind::Input, 0, 0, "in");
    auto op = put(inside, kind, 170, 0);
    auto out = put(inside, Kind::Output, 350, 0, "out");
    wire(inside, in, op, 0);
    wire(inside, in, op, 1);
    wire(inside, op, out);
    auto id = put(g, Kind::Circuit, x, 280, name);
    Node& chip = g.nodes.back();
    chip.definition = a.s.next_definition++;
    chip.revision = 1;
    chip.circuit = std::make_shared<Graph>(inside);
    auto added = put(inside, Kind::Relu, 350, 0);
    inside = move_node(inside, out, 530, 0).graph;
    inside = disconnect(inside, inside.edge_into({out, Side::In, 0})->id).graph;
    wire(inside, op, added);
    wire(inside, added, out);
    a.s.library.push_back({name, "2-2", inside, chip.definition, 2});
    return id;
  };
  auto left = makeChip(Kind::Sub, "차이", 350), right = makeChip(Kind::Add, "합", 680);
  auto spare = put(g, Kind::Relu, 530, 460);
  wire(g, io_node(g, "a"), left);
  wire(g, left, right);
  wire(g, right, io_node(g, "hi"));
  a.apply(g);
  a.reset_selection();
  a.selection = {left, right, spare};
  a.action("apply-revision");
  check(a.page == Page::None, "Mixed primitive selection offered a partial upgrade");
  a.selection = {left, right};
  check(has_revisions(a.s, a.selection), "Missing batch offer");
  auto one = review_revision(a.s, {left});
  auto two = review_revision(a.s, {right});
  check(one && one->error.empty() && two && two->error.empty(), "Individual updates should fit");
  a.action("apply-revision");
  check(a.revision_review && a.revision_review->candidate && !a.revision_review->error.empty() &&
            !findControl(host, @"confirm-revision").enabled,
        "Combined limit did not block batch");
  a.action("confirm-revision");
  check(a.graph() == g, "Rejected group changed a chip");
  press(host, @"back");
  a.apply(remove_node(g, spare).graph);
  g = a.graph();
  auto& revisedSecond = a.s.library.back().graph;
  auto validSecond = revisedSecond;
  auto removed = io_node(revisedSecond, "out");
  NodeId newId = revisedSecond.next_node++;
  for (auto& node : revisedSecond.nodes)
    if (node.id == removed)
      node.id = newId;
  for (auto& edge : revisedSecond.edges)
    if (edge.to.node == removed)
      edge.to.node = newId;
  a.action("apply-revision");
  check(a.revision_review && !a.revision_review->candidate &&
            a.revision_review->issues.at(right) == RevisionIssue::RemovedPort,
        "Lost connected port allowed a partial group");
  a.action("confirm-revision");
  check(a.graph() == g && a.graph().find(left)->revision == 1,
        "Individually valid chip applied despite peer rejection");
  press(host, @"back");
  revisedSecond = std::move(validSecond);
  a.action("apply-revision");
  check(a.revision_review->selected.size() == 2, "Batch lost a chip");
  screenshot(host.subviews.lastObject.subviews.lastObject, shots, "revision-group.png");
  press(host, @"back");
  check(a.graph() == g, "Cancelled group changed graph");
  a.action("apply-revision");
  auto dir = a.directory;
  auto file = dir / "batch-failed-write";
  std::ofstream(file) << "x";
  a.directory = file / "blocked";
  press(host, @"confirm-revision");
  check(a.graph() == g && a.page == Page::Revision, "Failed write partly applied group");
  a.directory = dir;
  press(host, @"confirm-revision");
  check(a.page == Page::None && a.graph().find(left)->revision == 2 && a.graph().find(right)->revision == 2 &&
            wire_cost(a.graph()) == wire_cost(g) + 2,
        "Confirmed group failed");
  Session restored;
  std::string error;
  check(read_session(dir, restored, false, error) && restored.history.now().find(left)->revision == 2 &&
            restored.history.now().find(right)->revision == 2,
        "Batch persistence");
  a.undo();
  check(a.graph() == g, "Batch requires more than one undo");
  a.undo(true);
  check(a.graph().find(left)->revision == 2 && a.graph().find(right)->revision == 2, "Batch redo");
}
int main(int argc, char** argv) {
  @autoreleasepool {
    if (argc != 1 && (argc != 3 || std::string(argv[1]) != "--shots"))
      return 2;
    std::filesystem::path shots = argc == 3 ? argv[2] : "";
    char tmp[] = "/tmp/nnc-composer.XXXXXX";
    auto root = mkdtemp(tmp);
    if (!root)
      return 1;
    try {
      if (!shots.empty())
        std::filesystem::create_directories(shots);
      // A detached test must never become the foreground application.
      NSApplication* app = [NSApplication sharedApplication];
      if (app.activationPolicy != NSApplicationActivationPolicyProhibited)
        [app setActivationPolicy:NSApplicationActivationPolicyProhibited];
      check(app.activationPolicy == NSApplicationActivationPolicyProhibited,
            "Could not set background-only policy");
      check(SDL_Init(SDL_INIT_EVENTS), SDL_GetError());
      Editor a;
      NSView* host = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 1440, 900)];
      auto platform =
          std::unique_ptr<Platform>(create_cocoa_platform(host, [&](auto k, auto v) { a.action(k, v); }));
      a.platform = platform.get();
      a.directory = root;
      a.s.start(sort2(), a.w, a.h - kHeaderHeight);
      auto board = a.graph();
      auto op = add_node(board, Kind::Sub, 530, 300);
      board = op.graph;
      auto spare = add_node(board, Kind::Relu, 760, 300);
      board = spare.graph;
      auto connectTo = [&](NodeId from, NodeId to, int input) {
        board = connect(board, {from, Side::Out, 0}, {to, Side::In, input}).graph;
      };
      connectTo(io_node(board, "a"), op.id, 0);
      connectTo(io_node(board, "b"), op.id, 1);
      connectTo(op.id, spare.id, 0);
      connectTo(spare.id, io_node(board, "hi"), 0);
      a.apply(board);
      a.selection = {op.id};
      a.node_id = op.id;
      a.action("save-circuit");
      auto& draft = *a.composer;
      check(draft.name == "Circuit 1" && [findControl(host, @"save").accessibilityLabel isEqual:@"Save"] &&
                [findControl(host, @"circuit-name").accessibilityLabel isEqual:@"Circuit name"],
            "Missing English default name or save control");
      NodeId pin = io_node(draft.graph, "in1"), pin2 = io_node(draft.graph, "in2"),
             out = io_node(draft.graph, "out1");
      check(pin && out && pin2 && !draft.all, "Missing selected interface");
      auto name = edit(host, @"circuit-name", @"비교");
      endEdit(name);
      auto f = edit(host, @"port-label", @"기준값", pin);
      auto text = [[NSTextView alloc] initWithFrame:NSZeroRect];
      [text setMarkedText:@"ㄱ" selectedRange:NSMakeRange(1, 0) replacementRange:NSMakeRange(NSNotFound, 0)];
      check(![f.delegate control:f textView:text doCommandBySelector:@selector(insertNewline:)] &&
                a.page == Page::Name && a.s.library.empty(),
            "Marked Return intercepted");
      [text unmarkText];
      check([f.delegate control:f textView:text doCommandBySelector:@selector(insertNewline:)] &&
                a.page == Page::Name && a.s.library.empty(),
            "Unmodified Return saved the circuit");
      endEdit(f);
      check([findControl(host, @"pin", pin).accessibilityLabel containsString:@"Input 기준값 shape and color"],
            "A user-authored Korean label was lost from the English picker");
      f = edit(host, @"port-label", @"임시", pin);
      [f.delegate control:f textView:text doCommandBySelector:@selector(cancelOperation:)];
      check([f.stringValue isEqual:@"기준값"] && a.page == Page::Name, "Field Escape");
      endEdit(f);
      f = edit(host, @"port-label", @"기준값", pin2);
      endEdit(f);
      auto originalField = findControl(host, @"port-label", pin);
      press(host, @"save");
      check(a.page == Page::Name && a.s.library.empty() &&
                findControl(host, @"port-label", pin) == originalField,
            "Duplicate accepted or fields replaced");
      f = edit(host, @"port-label", @"", pin2);
      endEdit(f);
      press(host, @"save");
      check(a.page == Page::Name && a.s.library.empty(), "Empty port label accepted");
      f = edit(host, @"port-label", @"12345678901234567", pin2);
      endEdit(f);
      press(host, @"save");
      check(a.page == Page::Name && a.s.library.empty(), "Overlong port label accepted");
      f = edit(host, @"port-label", @"　", pin2);
      endEdit(f);
      press(host, @"save");
      check(a.page == Page::Name && a.s.library.empty(), "Unicode whitespace accepted");
      endEdit(edit(host, @"port-label", @"b", pin2));
      endEdit(edit(host, @"port-label", @"기준값", out));  // same caption across directions is valid
      press(host, @"pin", pin);
      press(host, @"shape", 2);
      press(host, @"pin", pin);
      press(host, @"color", 3);
      press(host, @"pin", out);
      press(host, @"color", 2);
      press(host, @"all");
      check(draft.all && draft.graph.operation_count() == 2, "Whole scope");
      press(host, @"selection");
      check(!draft.all && draft.graph.find(pin)->color == 3, "Scope lost edits");
      press(host, @"graph-view");
      check(findControl(host, @"circuit-name") && !findControl(host, @"pin"), "Circuit view");
      screenshot(surface(host), shots, "graph-view.png");
      press(host, @"chip-view");
      screenshot(surface(host), shots, "chip.png");
      checkCenteredName(surface(host));
      checkPortAlignment(surface(host), draft.graph);
      press(host, @"pin", pin);
      screenshot(surface(host), shots, "picker.png");
      press(host, @"shape", 2);
      press(host, @"close");
      press(host, @"keep");
      press(host, @"fold-toggle");
      auto file = std::filesystem::path(root) / "regular-file";
      std::ofstream(file) << "x";
      a.directory = file / "blocked";
      press(host, @"save");
      check(a.page == Page::Name && a.graph() == board && a.s.library.empty() &&
                a.selection.contains(op.id) && a.composer->graph.find(pin)->shape == 2,
            "Failed save damaged draft or board");
      a.directory = root;
      auto shortcut = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                       location:NSZeroPoint
                                  modifierFlags:NSEventModifierFlagCommand
                                      timestamp:0
                                   windowNumber:0
                                        context:nil
                                     characters:@"\r"
                    charactersIgnoringModifiers:@"\r"
                                      isARepeat:NO
                                        keyCode:36];
      check([surface(host) handleKey:shortcut], "Command-Return did not reach the composer");
      check(a.page == Page::None && a.s.library.size() == 1 && a.s.library[0].name == "비교",
            "Save did not commit");
      const auto& chip = a.graph().nodes.back();
      check(chip.name == "비교" && chip.circuit && chip.circuit->find(pin)->shape == 2 &&
                chip.circuit->find(pin)->port_label() == "기준값",
            "Folded snapshot lost appearance");
      for (const auto& cs : a.s.puzzle.cases)
        check(evaluate(board, cs.inputs).output == evaluate(a.graph(), cs.inputs).output,
              "Fold changed function");
      if (!shots.empty()) {
        // Use the public, windowless CLI to render the on-disk snapshot back onto the Metal board.
        NSTask* task = [NSTask new];
        auto executable = std::filesystem::absolute(argv[0]).parent_path() / "workbench";
        task.executableURL = [NSURL fileURLWithPath:ns(executable.string())];
        task.arguments = @[
          @"--state-dir", ns(a.directory.string()), @"--shot", ns((shots / "folded-board.bmp").string())
        ];
        NSError* launchError = nil;
        if (![task launchAndReturnError:&launchError])
          throw std::runtime_error(launchError.localizedDescription.UTF8String);
        [task waitUntilExit];
        check(task.terminationStatus == 0, "Folded Metal snapshot failed");
      }
      Session restored;
      std::string error;
      check(read_session(root, restored, false, error) && restored.library.size() == 1, "Reload failed");
      const auto& saved = restored.library.front().graph;
      check(saved.find(pin)->name == "in1" && saved.find(pin)->port_label() == "기준값" &&
                saved.find(pin)->shape == 2 && saved.find(pin)->color == 3 && saved.find(out)->color == 2,
            "File round trip lost binding or artwork");
      a.s = restored;
      a.action("edit-0");
      a.action("save-circuit");
      check([(NSTextField*)findControl(host, @"port-label", pin) stringValue] &&
                [[(NSTextField*)findControl(host, @"port-label", pin) stringValue] isEqual:@"기준값"],
            "Reopened label");
      endEdit(edit(host, @"circuit-name", @"버릴 이름"));
      press(host, @"close");
      press(host, @"discard");
      check(a.s.library.front().name == "비교" && a.page == Page::None && a.definition_edit, "Cancel changed definition");
      a.action("exit-definition");
      a.action("edit-0");
      a.action("save-circuit");
      endEdit(edit(host, @"port-label", @"새 라벨", pin));
      press(host, @"save");
      check(a.s.library.front().graph.find(pin)->port_label() == "새 라벨" &&
                a.graph().nodes.back().circuit->find(pin)->port_label() == "기준값",
            "Editing definition changed placed snapshot");
      a.reset_selection();
      a.node_id = a.graph().nodes.back().id;
      a.selection.insert(a.node_id);
      // A real functional edit, in addition to the label edit: rectify the public output.
      auto& revised = a.s.library.front();
      auto previousOutput = *revised.graph.edge_into({out, Side::In, 0});
      auto oldEnd = *revised.graph.find(out);
      auto insert = add_node(revised.graph, Kind::Relu, oldEnd.x, oldEnd.y);
      insert.graph = move_node(insert.graph, out, oldEnd.x + 200, oldEnd.y).graph;
      revised.graph = disconnect(insert.graph, previousOutput.id).graph;
      revised.graph = connect(revised.graph, previousOutput.from, {insert.id, Side::In, 0}).graph;
      revised.graph = connect(revised.graph, {insert.id, Side::Out, 0}, previousOutput.to).graph;
      ++revised.revision;
      a.s.inspect();
      auto beforeRevision = a.graph();
      a.action("apply-revision");
      check(a.page == Page::Revision && a.graph() == beforeRevision,
            "Opening the review changed the circuit");
      check(findControl(host, @"confirm-revision").enabled &&
                a.revision_review->cost.find("+1") != std::string::npos &&
                a.revision_review->parts.find("+1") != std::string::npos,
            "Missing confirmation or pre-apply cost");
      screenshot(host.subviews.lastObject.subviews.lastObject, shots, "revision-comparison.png");
      press(host, @"back");
      check(a.graph() == beforeRevision, "Cancelling the comparison changed the circuit");
      a.action("apply-revision");
      press(host, @"confirm-revision");
      check(a.page == Page::None && !a.s.current() &&
                a.graph().nodes.back().circuit->find(pin)->port_label() == "새 라벨",
            "Revision did not adopt the reviewed circuit and invalidate its check");
      a.undo();
      check(a.graph() == beforeRevision, "Revision did not undo in one edit");
      checkWholeCircuit(a, host, shots);
      checkPassThroughInk(shots);
      checkBatchRevision(a,host,shots);
      // macOS may allocate a private, hidden text-services window while NSTextView is in use.
      for (NSWindow* win in NSApp.windows)
        check(!win.isVisible && !win.isKeyWindow && !win.isMainWindow, "AppKit presented a window");
      check(!host.window && !NSRunningApplication.currentApplication.active && !SDL_WasInit(SDL_INIT_VIDEO),
            "Composer test acquired desktop UI");
      std::filesystem::remove_all(root);
      SDL_Quit();
      puts("Composer: inline edits, scope, picker, validation, cancel, write failure, retry, fold and reopen "
           "passed; no visible windows or activation.");
      return 0;
    } catch (const std::exception& e) {
      fprintf(stderr, "%s (fixture %s)\n", e.what(), root);
      return 1;
    }
  }
}
