#pragma once
#include "language.hpp"
#import <AppKit/AppKit.h>
@interface NNCEditMenu : NSObject <NSMenuItemValidation>
@property(nonatomic) BOOL idle, selected, undoable, redoable;
- (instancetype)initWithWindow:(NSWindow*)window menuBar:(NSMenu*)bar invoke:(void (^)(NSString*))invoke;
- (void)uninstall;
- (void)setLanguage:(nnc::Language)language;
@end
