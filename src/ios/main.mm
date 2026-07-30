#import <UIKit/UIKit.h>
#import <QuartzCore/CAMetalLayer.h>

#include <cmath>

#include "game_runtime.hpp"
#include "../desktop/sdl_platform.hpp"

#ifndef MARIO_PARTY_RECOMPILED_FUNCTION_COUNT
#define MARIO_PARTY_RECOMPILED_FUNCTION_COUNT 0
#endif

#ifdef PARTYPAD_MARIO_PARTY_2
#define PARTYPAD_TITLE @"MARIO PARTY 2 PAD"
#define PARTYPAD_ROM_FILENAME @"marioparty2.us.z64"
#else
#define PARTYPAD_TITLE @"MARIO PARTY PAD"
#define PARTYPAD_ROM_FILENAME @"marioparty.us.z64"
#endif

@interface MarioPartyMetalView : UIView
@end

@implementation MarioPartyMetalView

+ (Class)layerClass {
    return CAMetalLayer.class;
}

@end

@interface MarioPartyPadViewController : UIViewController
@property(nonatomic, strong) UILabel *statusLabel;
@property(nonatomic, strong) UIStackView *diagnosticStack;
@property(nonatomic, strong) UIButton *controllerButton;
@property(nonatomic, strong) UIVisualEffectView *controllerPanel;
@property(nonatomic, strong) NSArray<UILabel *> *controllerLabels;
@property(nonatomic, strong) UILabel *audioLabel;
@property(nonatomic, strong) NSTimer *diagnosticTimer;
@end

static __weak MarioPartyPadViewController *activeViewController;

static void updateRuntimeStatus(const char *status) {
    NSString *message = [NSString stringWithUTF8String:status];
    dispatch_async(dispatch_get_main_queue(), ^{
        activeViewController.statusLabel.text = message;
        if ([message hasPrefix:@"Starting the real recompiled"]) {
            [UIView animateWithDuration:0.35
                animations:^{
                    activeViewController.diagnosticStack.alpha = 0.0;
                }
                completion:^(BOOL finished) {
                    (void)finished;
                    activeViewController.diagnosticStack.hidden = YES;
                }];
        }
    });
}

@implementation MarioPartyPadViewController

- (void)updateMetalDrawableSize {
    if (![self.view.layer isKindOfClass:CAMetalLayer.class]) {
        return;
    }

    UIScreen *screen = self.view.window.screen ?: UIScreen.mainScreen;
    const CGFloat scale = screen.scale;
    const CGSize viewSize = self.view.bounds.size;
    const CGSize drawableSize = CGSizeMake(
        round(viewSize.width * scale),
        round(viewSize.height * scale));

    self.view.contentScaleFactor = scale;
    CAMetalLayer *metalLayer = (CAMetalLayer *)self.view.layer;
    metalLayer.contentsScale = scale;
    if (!CGSizeEqualToSize(metalLayer.drawableSize, drawableSize)) {
        metalLayer.drawableSize = drawableSize;
    }
}

- (void)toggleControllerPanel {
    self.controllerPanel.hidden = !self.controllerPanel.hidden;
    [self updateDiagnostics];
}

- (void)updateDiagnostics {
    if (self.controllerPanel.hidden) {
        return;
    }

    const auto controllers =
        marioparty::platform::controller_diagnostics();
    for (NSUInteger index = 0; index < self.controllerLabels.count; ++index) {
        UILabel *label = self.controllerLabels[index];
        const auto& controller = controllers[index];
        if (!controller.connected) {
            label.text = [NSString stringWithFormat:
                @"P%lu  —  Not connected",
                (unsigned long)(index + 1)];
            label.textColor = [UIColor colorWithWhite:0.72 alpha:1.0];
            continue;
        }

        NSString *name = [NSString
            stringWithUTF8String:controller.name.c_str()];
        label.text = [NSString stringWithFormat:
            @"P%lu  %@\nButtons %04X    Stick %+.2f, %+.2f",
            (unsigned long)(index + 1),
            name,
            controller.buttons,
            controller.x,
            controller.y];
        label.textColor =
            controller.buttons != 0 ||
                    fabsf(controller.x) > 0.05F ||
                    fabsf(controller.y) > 0.05F
                ? [UIColor colorWithRed:0.35 green:1.0 blue:0.55 alpha:1.0]
                : UIColor.whiteColor;
    }

    const auto audio = marioparty::platform::audio_diagnostics();
    self.audioLabel.text = [NSString stringWithFormat:
        @"Audio queue: %u frames  •  empty: %llu  •  max gap: %llu ms",
        audio.queued_frames,
        (unsigned long long)audio.empty_queue_observations,
        (unsigned long long)audio.maximum_queue_gap_ms];
}

- (void)loadView {
    self.view = [[MarioPartyMetalView alloc]
        initWithFrame:UIScreen.mainScreen.bounds];
}

- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor =
        [UIColor colorWithRed:0.035 green:0.047 blue:0.075 alpha:1.0];

    UILabel *title = [[UILabel alloc] init];
    title.translatesAutoresizingMaskIntoConstraints = NO;
    title.text = PARTYPAD_TITLE;
    title.textColor = [UIColor colorWithRed:1.0 green:0.82 blue:0.18 alpha:1.0];
    title.font = [UIFont boldSystemFontOfSize:42.0];
    title.textAlignment = NSTextAlignmentCenter;

    activeViewController = self;
    self.statusLabel = [[UILabel alloc] init];
    self.statusLabel.translatesAutoresizingMaskIntoConstraints = NO;
    self.statusLabel.text = [NSString stringWithFormat:
        @"Native iPad runtime ready\n%d recompiled game functions",
        MARIO_PARTY_RECOMPILED_FUNCTION_COUNT];
    self.statusLabel.textColor = UIColor.whiteColor;
    self.statusLabel.font =
        [UIFont systemFontOfSize:22.0 weight:UIFontWeightSemibold];
    self.statusLabel.textAlignment = NSTextAlignmentCenter;
    self.statusLabel.numberOfLines = 0;

    UILabel *next = [[UILabel alloc] init];
    next.translatesAutoresizingMaskIntoConstraints = NO;
    next.text = @"Loading the native Metal renderer…";
    next.textColor = [UIColor colorWithWhite:0.72 alpha:1.0];
    next.font = [UIFont systemFontOfSize:16.0];
    next.textAlignment = NSTextAlignmentCenter;
    next.numberOfLines = 0;

    UIStackView *stack = [[UIStackView alloc]
        initWithArrangedSubviews:@[title, self.statusLabel, next]];
    self.diagnosticStack = stack;
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    stack.axis = UILayoutConstraintAxisVertical;
    stack.alignment = UIStackViewAlignmentFill;
    stack.spacing = 24.0;

    [self.view addSubview:stack];
    [NSLayoutConstraint activateConstraints:@[
        [stack.centerXAnchor constraintEqualToAnchor:self.view.centerXAnchor],
        [stack.centerYAnchor constraintEqualToAnchor:self.view.centerYAnchor],
        [stack.leadingAnchor
            constraintGreaterThanOrEqualToAnchor:self.view.leadingAnchor
            constant:48.0],
        [stack.trailingAnchor
            constraintLessThanOrEqualToAnchor:self.view.trailingAnchor
            constant:-48.0],
    ]];

    self.controllerButton = [UIButton buttonWithType:UIButtonTypeSystem];
    self.controllerButton.translatesAutoresizingMaskIntoConstraints = NO;
    [self.controllerButton setTitle:@"Controllers" forState:UIControlStateNormal];
    self.controllerButton.titleLabel.font =
        [UIFont systemFontOfSize:16.0 weight:UIFontWeightBold];
    self.controllerButton.backgroundColor =
        [UIColor colorWithWhite:0.08 alpha:0.82];
    self.controllerButton.tintColor = UIColor.whiteColor;
    self.controllerButton.layer.cornerRadius = 12.0;
    self.controllerButton.contentEdgeInsets =
        UIEdgeInsetsMake(10.0, 14.0, 10.0, 14.0);
    [self.controllerButton
        addTarget:self
        action:@selector(toggleControllerPanel)
        forControlEvents:UIControlEventTouchUpInside];
    [self.view addSubview:self.controllerButton];

    UIBlurEffect *blur =
        [UIBlurEffect effectWithStyle:UIBlurEffectStyleSystemChromeMaterialDark];
    self.controllerPanel =
        [[UIVisualEffectView alloc] initWithEffect:blur];
    self.controllerPanel.translatesAutoresizingMaskIntoConstraints = NO;
    self.controllerPanel.layer.cornerRadius = 18.0;
    self.controllerPanel.clipsToBounds = YES;
    self.controllerPanel.hidden = YES;

    NSMutableArray<UILabel *> *controllerLabels = [NSMutableArray array];
    NSMutableArray<UIView *> *diagnosticViews = [NSMutableArray array];
    UILabel *panelTitle = [[UILabel alloc] init];
    panelTitle.text = @"LOCAL MULTIPLAYER TEST";
    panelTitle.textColor =
        [UIColor colorWithRed:1.0 green:0.82 blue:0.18 alpha:1.0];
    panelTitle.font = [UIFont boldSystemFontOfSize:17.0];
    [diagnosticViews addObject:panelTitle];
    for (NSUInteger index = 0; index < 4; ++index) {
        UILabel *label = [[UILabel alloc] init];
        label.numberOfLines = 2;
        label.font = [UIFont monospacedSystemFontOfSize:14.0
            weight:UIFontWeightSemibold];
        [controllerLabels addObject:label];
        [diagnosticViews addObject:label];
    }
    self.controllerLabels = controllerLabels;

    self.audioLabel = [[UILabel alloc] init];
    self.audioLabel.numberOfLines = 1;
    self.audioLabel.textColor = [UIColor colorWithWhite:0.72 alpha:1.0];
    self.audioLabel.font = [UIFont monospacedSystemFontOfSize:11.0
        weight:UIFontWeightRegular];
    [diagnosticViews addObject:self.audioLabel];

    UIStackView *controllerStack = [[UIStackView alloc]
        initWithArrangedSubviews:diagnosticViews];
    controllerStack.translatesAutoresizingMaskIntoConstraints = NO;
    controllerStack.axis = UILayoutConstraintAxisVertical;
    controllerStack.spacing = 12.0;
    [self.controllerPanel.contentView addSubview:controllerStack];
    [self.view addSubview:self.controllerPanel];

    UILayoutGuide *safe = self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [self.controllerButton.topAnchor constraintEqualToAnchor:safe.topAnchor
            constant:12.0],
        [self.controllerButton.trailingAnchor
            constraintEqualToAnchor:safe.trailingAnchor constant:-12.0],
        [self.controllerPanel.topAnchor
            constraintEqualToAnchor:self.controllerButton.bottomAnchor
            constant:10.0],
        [self.controllerPanel.trailingAnchor
            constraintEqualToAnchor:self.controllerButton.trailingAnchor],
        [self.controllerPanel.widthAnchor constraintEqualToConstant:430.0],
        [controllerStack.topAnchor
            constraintEqualToAnchor:self.controllerPanel.contentView.topAnchor
            constant:18.0],
        [controllerStack.bottomAnchor
            constraintEqualToAnchor:self.controllerPanel.contentView.bottomAnchor
            constant:-18.0],
        [controllerStack.leadingAnchor
            constraintEqualToAnchor:self.controllerPanel.contentView.leadingAnchor
            constant:18.0],
        [controllerStack.trailingAnchor
            constraintEqualToAnchor:self.controllerPanel.contentView.trailingAnchor
            constant:-18.0],
    ]];

    self.diagnosticTimer = [NSTimer
        scheduledTimerWithTimeInterval:0.1
        target:self
        selector:@selector(updateDiagnostics)
        userInfo:nil
        repeats:YES];

    NSString *documents = NSSearchPathForDirectoriesInDomains(
        NSDocumentDirectory,
        NSUserDomainMask,
        YES).firstObject;
    NSString *rom =
        [documents stringByAppendingPathComponent:PARTYPAD_ROM_FILENAME];
    CAMetalLayer *metalLayer = (CAMetalLayer *)self.view.layer;
    metalLayer.opaque = YES;
    metalLayer.framebufferOnly = NO;
    metalLayer.presentsWithTransaction = NO;
    [self updateMetalDrawableSize];
    mario_party_ios_start(
        rom.fileSystemRepresentation,
        documents.fileSystemRepresentation,
        (__bridge void *)self.view,
        (__bridge void *)metalLayer,
        updateRuntimeStatus);
}

- (void)viewDidLayoutSubviews {
    [super viewDidLayoutSubviews];
    [self updateMetalDrawableSize];
}

- (void)viewDidAppear:(BOOL)animated {
    [super viewDidAppear:animated];
    [self setNeedsStatusBarAppearanceUpdate];
    [self updateMetalDrawableSize];
}

- (void)dealloc {
    [self.diagnosticTimer invalidate];
}

- (BOOL)prefersStatusBarHidden {
    return YES;
}

- (BOOL)prefersHomeIndicatorAutoHidden {
    return YES;
}

- (UIRectEdge)preferredScreenEdgesDeferringSystemGestures {
    return UIRectEdgeAll;
}

@end

@interface MarioPartyPadAppDelegate : UIResponder <UIApplicationDelegate>
@property(nonatomic, strong) UIWindow *window;
@end

@implementation MarioPartyPadAppDelegate

- (BOOL)application:(UIApplication *)application
    didFinishLaunchingWithOptions:(NSDictionary *)launchOptions {
    (void)application;
    (void)launchOptions;

    self.window = [[UIWindow alloc] initWithFrame:UIScreen.mainScreen.bounds];
    self.window.rootViewController =
        [[MarioPartyPadViewController alloc] init];
    [self.window makeKeyAndVisible];
    return YES;
}

@end

int main(int argc, char *argv[]) {
    @autoreleasepool {
        return UIApplicationMain(
            argc,
            argv,
            nil,
            NSStringFromClass(MarioPartyPadAppDelegate.class));
    }
}
