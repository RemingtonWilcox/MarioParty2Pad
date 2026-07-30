#import <UIKit/UIKit.h>
#import <QuartzCore/CAMetalLayer.h>

#include "game_runtime.hpp"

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

    NSString *documents = NSSearchPathForDirectoriesInDomains(
        NSDocumentDirectory,
        NSUserDomainMask,
        YES).firstObject;
    NSString *rom =
        [documents stringByAppendingPathComponent:PARTYPAD_ROM_FILENAME];
    CAMetalLayer *metalLayer = (CAMetalLayer *)self.view.layer;
    metalLayer.opaque = YES;
    metalLayer.framebufferOnly = NO;
    metalLayer.contentsScale = UIScreen.mainScreen.scale;
    mario_party_ios_start(
        rom.fileSystemRepresentation,
        documents.fileSystemRepresentation,
        (__bridge void *)self.view,
        (__bridge void *)metalLayer,
        updateRuntimeStatus);
}

- (BOOL)prefersHomeIndicatorAutoHidden {
    return YES;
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
