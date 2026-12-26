#include "base/platform/mac/base_confirm_quit.h"

#include "base/platform/mac/base_utilities_mac.h"


#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>

namespace {

constexpr auto kShowDuration = crl::time(1500);

constexpr auto kWindowFadeOutDuration = crl::time(200);

constexpr auto kDoubleTapTimeDelta = crl::time(320);

constexpr auto kTimeDeltaFuzzFactor = crl::time(1000);

}

@class ConfirmQuitFrameView;

@interface ConfirmQuitPanelController : NSWindowController<NSWindowDelegate> {
@private
	ConfirmQuitFrameView* _contentView;
	NSString *_message;
}

+ (ConfirmQuitPanelController*)sharedControllerWithMessage:(NSString*)message;

- (BOOL)runModalLoopForApplication:(NSApplication*)app;

- (void)showWindow:(id)sender;

- (void)dismissPanel;

@end

@interface ConfirmQuitFrameView : NSView {
@private
	NSTextField* _message;
}
- (void)setMessageText:(NSString*)text;
@end

@implementation ConfirmQuitFrameView

- (instancetype)initWithFrame:(NSRect)frameRect {
	if ((self = [super initWithFrame:frameRect])) {
		_message = [[NSTextField alloc] initWithFrame:NSZeroRect];
		[_message setEditable:NO];
		[_message setSelectable:NO];
		[_message setBezeled:NO];
		[_message setDrawsBackground:NO];
		[_message setFont:[NSFont boldSystemFontOfSize:24]];
		[_message setTextColor:[NSColor whiteColor]];
		[self addSubview:_message];
		[_message release];
	}
	return self;
}

- (void)drawRect:(NSRect)dirtyRect {
	const CGFloat kCornerRadius = 9.0;
	NSBezierPath* path = [NSBezierPath
		bezierPathWithRoundedRect:[self bounds]
		xRadius:kCornerRadius
		yRadius:kCornerRadius];

	NSColor* fillColor = [NSColor colorWithCalibratedWhite:0.2 alpha:0.75];
	[fillColor set];
	[path fill];
}

- (void)setMessageText:(NSString*)text {
	const CGFloat kHorizontalPadding = 30;

	NSMutableAttributedString *attrString
		= [[NSMutableAttributedString alloc] initWithString:text];
	NSShadow *textShadow = [[NSShadow alloc] init];
	const auto guard = gsl::finally([&] {
		[textShadow release];
		[attrString release];
	});
	[textShadow
		setShadowColor:[NSColor
			colorWithCalibratedWhite:0
			alpha:0.6]];
	[textShadow setShadowOffset:NSMakeSize(0, -1)];
	[textShadow setShadowBlurRadius:1.0];
	[attrString addAttribute:NSShadowAttributeName
					 value:textShadow
					 range:NSMakeRange(0, [text length])];
	[_message setAttributedStringValue:attrString];

	[_message sizeToFit];
	NSRect messageFrame = [_message frame];
	NSRect frameInViewSpace
		= [_message convertRect:[[self window] frame] fromView:nil];

	if (NSWidth(messageFrame) > NSWidth(frameInViewSpace)) {
		frameInViewSpace.size.width = NSWidth(messageFrame) + kHorizontalPadding;
	}

	messageFrame.origin.x = NSWidth(frameInViewSpace) / 2 - NSMidX(messageFrame);
	messageFrame.origin.y = NSHeight(frameInViewSpace) / 2 - NSMidY(messageFrame);

	[[self window]
		setFrame:[_message convertRect:frameInViewSpace toView:nil]
		display:YES];
	[_message setFrame:messageFrame];
}

@end


@interface FadeAllWindowsAnimation : NSAnimation<NSAnimationDelegate> {
@private
	NSApplication* _application;
}
- (instancetype)initWithApplication:(NSApplication*)app
				  animationDuration:(NSTimeInterval)duration;
@end

@implementation FadeAllWindowsAnimation

- (instancetype)initWithApplication:(NSApplication*)app
				  animationDuration:(NSTimeInterval)duration {
	if ((self = [super initWithDuration:duration
					   animationCurve:NSAnimationLinear])) {
		_application = app;
		[self setDelegate:self];
	}
	return self;
}

- (void)setCurrentProgress:(NSAnimationProgress)progress {
	for (NSWindow* window in [_application windows]) {
		[window setAlphaValue:1.0 - progress];
	}
}

- (void)animationDidStop:(NSAnimation*)anim {
	[self autorelease];
}

@end


@interface ConfirmQuitPanelController (Private) <CAAnimationDelegate>
- (void)animateFadeOut;
- (NSEvent*)pumpEventQueueForKeyUp:(NSApplication*)app untilDate:(NSDate*)date;
- (void)hideAllWindowsForApplication:(NSApplication*)app
						withDuration:(NSTimeInterval)duration;
- (void)sendAccessibilityAnnouncement;
@end

ConfirmQuitPanelController* g_confirmQuitPanelController = nil;


@implementation ConfirmQuitPanelController

+ (ConfirmQuitPanelController*)sharedControllerWithMessage:(NSString*)message {
	if (!g_confirmQuitPanelController) {
		g_confirmQuitPanelController =
			[[ConfirmQuitPanelController alloc] initWithMessage:message];
	}
	return [[g_confirmQuitPanelController retain] autorelease];
}

- (instancetype)initWithMessage:(NSString*)message {
	const NSRect kWindowFrame = NSMakeRect(0, 0, 350, 70);
	NSWindow *window
		= [[NSWindow alloc]
		   initWithContentRect:kWindowFrame
		   styleMask:NSWindowStyleMaskBorderless
		   backing:NSBackingStoreBuffered
		   defer:NO];
	const auto guard = gsl::finally([&] { [window release]; });

	if ((self = [super initWithWindow:window])) {
		[window setDelegate:self];
		[window setBackgroundColor:[NSColor clearColor]];
		[window setOpaque:NO];
		[window setHasShadow:NO];

		NSRect frame = [[window contentView] frame];
		_contentView = [[ConfirmQuitFrameView alloc] initWithFrame:frame];

		[window setContentView:_contentView];

		_message = [message retain];
		[_contentView setMessageText:_message];
		[_contentView release];
	}
	return self;
}

- (BOOL)runModalLoopForApplication:(NSApplication*)app {
	ConfirmQuitPanelController *keepAlive = [self retain];
	const auto guard = gsl::finally([&] { [keepAlive release]; });

	static auto lastQuitAttempt = crl::time();
	const auto timeNow = crl::now();
	if (lastQuitAttempt && (timeNow - lastQuitAttempt) < kTimeDeltaFuzzFactor) {
		[self hideAllWindowsForApplication:app withDuration:0];
		NSEvent* nextEvent = [self
			pumpEventQueueForKeyUp:app
			untilDate:[NSDate distantFuture]];
		[app discardEventsMatchingMask:NSEventMaskAny beforeEvent:nextEvent];
		return YES;
	} else {
		lastQuitAttempt = timeNow;
	}

	[self showWindow:self];

	[self sendAccessibilityAnnouncement];

	const auto targetDate = crl::now() + kShowDuration;
	BOOL willQuit = NO;
	NSEvent* nextEvent = nil;
	do {
		NSDate* waitDate = [NSDate
			dateWithTimeIntervalSinceNow:(kShowDuration - kTimeDeltaFuzzFactor) / 1000.];
		nextEvent = [self pumpEventQueueForKeyUp:app untilDate:waitDate];

		if (!willQuit) {
			const auto now = crl::now();
			const auto difference = (targetDate - now);
			if (difference < kTimeDeltaFuzzFactor) {
				willQuit = YES;

				[self
					hideAllWindowsForApplication:app
					withDuration:kWindowFadeOutDuration / 1000.];
			}
		}
	} while (!nextEvent);

	[app discardEventsMatchingMask:NSEventMaskAny beforeEvent:nextEvent];

	if (willQuit) {
		return YES;
	} else {
		[self dismissPanel];
		return NO;
	}

	return YES;
}

- (void)windowWillClose:(NSNotification*)notif {
  [[self window] setAnimations:@{}];
  g_confirmQuitPanelController = nil;
  [self autorelease];
}

- (void)showWindow:(id)sender {
	ConfirmQuitPanelController *keepAlive = [self retain];
	const auto guard = gsl::finally([&] { [keepAlive release]; });
	[[self window] setAnimations:@{}];
	[[self window] center];
	[[self window] setAlphaValue:1.0];
	[super showWindow:sender];
}

- (void)dismissPanel {
	[self
		performSelector:@selector(animateFadeOut)
		withObject:nil
		afterDelay:1.0];
}

- (void)animateFadeOut {
	NSWindow* window = [self window];
	CAAnimation *animation
		= [[window animationForKey:@"alphaValue"] copy];
	const auto guard = gsl::finally([&] { [animation release]; });
	[animation setDelegate:self];
	[animation setDuration:0.2];
	NSMutableDictionary* dictionary
		= [NSMutableDictionary dictionaryWithDictionary:[window animations]];
	dictionary[@"alphaValue"] = animation;
	[window setAnimations:dictionary];
	[[window animator] setAlphaValue:0.0];
}

- (void)animationDidStart:(CAAnimation*)theAnimation {
}

- (void)animationDidStop:(CAAnimation*)theAnimation finished:(BOOL)finished {
	[self close];
}

- (NSEvent*)pumpEventQueueForKeyUp:(NSApplication*)app untilDate:(NSDate*)date {
	return [app
		nextEventMatchingMask:NSEventMaskKeyUp
		untilDate:date
		inMode:NSEventTrackingRunLoopMode
		dequeue:YES];
}

- (void)hideAllWindowsForApplication:(NSApplication*)app
						withDuration:(NSTimeInterval)duration {
	FadeAllWindowsAnimation* animation =
		[[FadeAllWindowsAnimation alloc] initWithApplication:app
										 animationDuration:duration];
	[animation startAnimation];
}

- (void)sendAccessibilityAnnouncement {
	NSAccessibilityPostNotificationWithUserInfo(
		[NSApp mainWindow], NSAccessibilityAnnouncementRequestedNotification, @{
			NSAccessibilityAnnouncementKey : _message,
			NSAccessibilityPriorityKey : @(NSAccessibilityPriorityHigh),
		});
}

@end

namespace Platform::ConfirmQuit {
namespace {

[[nodiscard]] NSMenuItem *QuitMenuItem() {
	NSMenu* mainMenu = [NSApp mainMenu];
	NSMenu* appMenu = [[mainMenu itemAtIndex:0] submenu];
	for (NSMenuItem* item in [appMenu itemArray]) {
		if ([item action] == @selector(terminate:)) {
			return item;
		}
	}

	NSMenuItem* item = [[[NSMenuItem alloc]
		initWithTitle:@""
		action:@selector(terminate:)
		keyEquivalent:@"q"] autorelease];
	item.keyEquivalentModifierMask = NSEventModifierFlagCommand;
	return item;
}

[[nodiscard]] QString KeyCombinationForMenuItem(NSMenuItem *item) {
	auto result = QString();

	NSUInteger modifiers = item.keyEquivalentModifierMask;
	if (modifiers & NSEventModifierFlagCommand) {
		result.append(QChar(0x2318));
	}
	if (modifiers & NSEventModifierFlagControl) {
		result.append(QChar(0x2303));
	}
	if (modifiers & NSEventModifierFlagOption) {
		result.append(QChar(0x2325));
	}
	if (modifiers & NSEventModifierFlagShift) {
		result.append(QChar(0x21E7));
	}
	result.append(NS2QString([item.keyEquivalent uppercaseString]));

	return result;
}

[[nodiscard]] QString KeyCommandString() {
	return KeyCombinationForMenuItem(QuitMenuItem());
}

}

bool RunModal(QString text) {
	return [[ConfirmQuitPanelController sharedControllerWithMessage:Q2NSString(text)]
		runModalLoopForApplication:NSApp];
}

QString QuitKeysString() {
	return KeyCommandString();
}

}
