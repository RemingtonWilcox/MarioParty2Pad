#import <UIKit/UIKit.h>

#ifndef MARIO_PARTY_RECOMPILED_FUNCTION_COUNT
#define MARIO_PARTY_RECOMPILED_FUNCTION_COUNT 0
#endif

@interface MarioPartyPadViewController : UIViewController
@end

@implementation MarioPartyPadViewController

- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor =
        [UIColor colorWithRed:0.035 green:0.047 blue:0.075 alpha:1.0];

    UILabel *title = [[UILabel alloc] init];
    title.translatesAutoresizingMaskIntoConstraints = NO;
    title.text = @"MARIO PARTY PAD";
    title.textColor = [UIColor colorWithRed:1.0 green:0.82 blue:0.18 alpha:1.0];
    title.font = [UIFont boldSystemFontOfSize:42.0];
    title.textAlignment = NSTextAlignmentCenter;

    UILabel *status = [[UILabel alloc] init];
    status.translatesAutoresizingMaskIntoConstraints = NO;
    status.text = [NSString stringWithFormat:
        @"Native iPad shell is running\n%d recompiled game functions ready",
        MARIO_PARTY_RECOMPILED_FUNCTION_COUNT];
    status.textColor = UIColor.whiteColor;
    status.font = [UIFont systemFontOfSize:22.0 weight:UIFontWeightSemibold];
    status.textAlignment = NSTextAlignmentCenter;
    status.numberOfLines = 0;

    UILabel *next = [[UILabel alloc] init];
    next.translatesAutoresizingMaskIntoConstraints = NO;
    next.text =
        @"Next up: same-thread process scheduler + RT64 Metal renderer";
    next.textColor = [UIColor colorWithWhite:0.72 alpha:1.0];
    next.font = [UIFont systemFontOfSize:16.0];
    next.textAlignment = NSTextAlignmentCenter;
    next.numberOfLines = 0;

    UIStackView *stack = [[UIStackView alloc]
        initWithArrangedSubviews:@[title, status, next]];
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
