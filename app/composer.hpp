#pragma once
#import <AppKit/AppKit.h>
#include "platform.hpp"

namespace nnc {
inline constexpr unsigned panelInk = 0x262722, panelPaper = 0xf9f7ef, panelLine = 0xd2d0c7;
inline constexpr unsigned panelTeal = 0x096756, panelMuted = 0x66685f;
}

static inline NSString* ns(const std::string& s) { return [NSString stringWithUTF8String:s.c_str()]; }
static inline NSColor* rgb(unsigned n, float a = 1) {
  return [NSColor colorWithSRGBRed:((n >> 16) & 255) / 255.
                             green:((n >> 8) & 255) / 255.
                              blue:(n & 255) / 255.
                             alpha:a];
}
@interface NNCFlipped : NSView
@end
@interface NNCButton : NSButton
@end
@interface NNCPreview : NNCFlipped {
 @public
  nnc::Graph graph;
}
@end

NSView* revisionComparison(const nnc::RevisionReview&, NSRect frame, nnc::Language language);

@interface NNCComposer : NNCFlipped
@property BOOL reducedMotion;
- (instancetype)initWithFrame:(NSRect)frame
                        draft:(nnc::CircuitDraft&)draft
                      editing:(BOOL)editing
                     language:(nnc::Language)language
                       action:(void (^)(NSString*, NSString*))action;
- (void)showError:(NSString*)message field:(std::optional<nnc::NodeId>)tag;
- (NSPoint)flightOriginIn:(NSView*)host;
- (void)dismissPicker;
- (BOOL)handleKey:(NSEvent*)event;
@end
