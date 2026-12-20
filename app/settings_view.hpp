#pragma once
#import "composer.hpp"

@interface NNCSettings : NNCFlipped
- (instancetype)initWithFrame:(NSRect)r action:(void (^)(NSString*, NSString*))action;
- (void)show:(nnc::Page)page values:(const nnc::Settings&)values canGoHome:(BOOL)canGoHome;
- (BOOL)handleKey:(NSEvent*)event;
@end

// Pure presentation: the final frame and hit geometry are available throughout the short entrance.
void paperEntrance(NSView* view, bool reduced, CGFloat dx, CGFloat dy, CGFloat scale, double seconds);
