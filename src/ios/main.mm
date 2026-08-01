#import <UIKit/UIKit.h>
#import <QuartzCore/CAMetalLayer.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <CommonCrypto/CommonDigest.h>

#include <cmath>

#include "game_runtime.hpp"
#include "../desktop/sdl_platform.hpp"
#include "miniz.h"

#ifndef MARIO_PARTY_RECOMPILED_FUNCTION_COUNT
#define MARIO_PARTY_RECOMPILED_FUNCTION_COUNT 0
#endif

#ifdef PARTYPAD_MARIO_PARTY_2
#define PARTYPAD_TITLE @"MARIO PARTY 2 PAD"
#define PARTYPAD_GAME_NAME @"Mario Party 2"
#define PARTYPAD_ROM_FILENAME @"marioparty2.us.z64"
#define PARTYPAD_ROM_SHA1 @"166eda1c05670d337e2c3f15a5db528ae1e5d6e3"
#else
#define PARTYPAD_TITLE @"MARIO PARTY PAD"
#define PARTYPAD_GAME_NAME @"Mario Party"
#define PARTYPAD_ROM_FILENAME @"marioparty.us.z64"
#define PARTYPAD_ROM_SHA1 @"1159bd56730094bfc71be30113e1cfc8bacf34f3"
#endif

@interface MarioPartyMetalView : UIView
@end

@implementation MarioPartyMetalView

+ (Class)layerClass {
    return CAMetalLayer.class;
}

@end

@interface MarioPartyPadViewController : UIViewController
    <UIDocumentPickerDelegate>
@property(nonatomic, strong) UILabel *statusLabel;
@property(nonatomic, strong) UILabel *nextLabel;
@property(nonatomic, strong) UIStackView *diagnosticStack;
@property(nonatomic, strong) UIButton *importButton;
@property(nonatomic, strong) UIActivityIndicatorView *importSpinner;
@property(nonatomic, strong) UIButton *controllerButton;
@property(nonatomic, strong) UIVisualEffectView *controllerPanel;
@property(nonatomic, strong) NSArray<UILabel *> *controllerLabels;
@property(nonatomic, strong) UILabel *audioLabel;
@property(nonatomic, strong) NSTimer *diagnosticTimer;
@property(nonatomic, copy) NSString *documentsPath;
@property(nonatomic, assign) BOOL runtimeLaunchStarted;
- (void)handleRuntimeStatus:(NSString *)message;
@end

static __weak MarioPartyPadViewController *activeViewController;

static void updateRuntimeStatus(const char *status) {
    NSString *message = [NSString stringWithUTF8String:status];
    dispatch_async(dispatch_get_main_queue(), ^{
        [activeViewController handleRuntimeStatus:message];
    });
}

@implementation MarioPartyPadViewController

- (NSString *)canonicalROMPath {
    return [self.documentsPath
        stringByAppendingPathComponent:PARTYPAD_ROM_FILENAME];
}

- (NSString *)sha1ForData:(NSData *)data {
    unsigned char digest[CC_SHA1_DIGEST_LENGTH];
    CC_SHA1(data.bytes, (CC_LONG)data.length, digest);

    NSMutableString *result =
        [NSMutableString stringWithCapacity:CC_SHA1_DIGEST_LENGTH * 2];
    for (NSUInteger index = 0; index < CC_SHA1_DIGEST_LENGTH; ++index) {
        [result appendFormat:@"%02x", digest[index]];
    }
    return result;
}

- (NSData *)supportedROMFromZipURL:(NSURL *)sourceURL
    error:(NSError **)error {
    mz_zip_archive archive = {};
    if (!mz_zip_reader_init_file(
            &archive, sourceURL.fileSystemRepresentation, 0)) {
        if (error != nullptr) {
            *error = [NSError errorWithDomain:@"MarioParty2PadImport"
                code:1
                userInfo:@{NSLocalizedDescriptionKey:
                    @"The selected ZIP file could not be opened."}];
        }
        return nil;
    }

    NSData *matchedROM = nil;
    const mz_uint fileCount = mz_zip_reader_get_num_files(&archive);
    for (mz_uint index = 0; index < fileCount; ++index) {
        mz_zip_archive_file_stat stat = {};
        if (!mz_zip_reader_file_stat(&archive, index, &stat) ||
            mz_zip_reader_is_file_a_directory(&archive, index) ||
            stat.m_uncomp_size != 32ULL * 1024ULL * 1024ULL) {
            continue;
        }

        size_t extractedSize = 0;
        void *bytes = mz_zip_reader_extract_to_heap(
            &archive, index, &extractedSize, 0);
        if (bytes == nullptr) {
            continue;
        }

        NSData *candidate = [[NSData alloc] initWithBytesNoCopy:bytes
            length:extractedSize
            deallocator:^(void *buffer, NSUInteger length) {
                (void)length;
                mz_free(buffer);
            }];
        if ([[self sha1ForData:candidate]
                caseInsensitiveCompare:PARTYPAD_ROM_SHA1] == NSOrderedSame) {
            matchedROM = candidate;
            break;
        }
    }
    mz_zip_reader_end(&archive);

    if (matchedROM == nil && error != nullptr) {
        *error = [NSError errorWithDomain:@"MarioParty2PadImport"
            code:2
            userInfo:@{NSLocalizedDescriptionKey: [NSString stringWithFormat:
                @"That ZIP does not contain the supported %@ USA ROM.",
                PARTYPAD_GAME_NAME]}];
    }
    return matchedROM;
}

- (void)showImportReadyWithMessage:(NSString *)message isError:(BOOL)isError {
    self.statusLabel.text = message;
    self.statusLabel.textColor = isError
        ? [UIColor colorWithRed:1.0 green:0.42 blue:0.35 alpha:1.0]
        : UIColor.whiteColor;
    self.nextLabel.text = [NSString stringWithFormat:
        @"Select your own unmodified %@ USA ROM (.z64 or .zip).\n"
         "It stays on this iPad and is never uploaded.",
        PARTYPAD_GAME_NAME];
    self.importButton.hidden = NO;
    self.importButton.enabled = YES;
    [self.importSpinner stopAnimating];
}

- (void)startRuntimeWithROMPath:(NSString *)romPath {
    if (self.runtimeLaunchStarted) {
        return;
    }
    self.runtimeLaunchStarted = YES;
    self.statusLabel.textColor = UIColor.whiteColor;
    self.statusLabel.text = @"ROM verified.";
    self.nextLabel.text = @"Starting the native Metal game…";
    self.importButton.hidden = YES;
    [self.importSpinner startAnimating];

    CAMetalLayer *metalLayer = (CAMetalLayer *)self.view.layer;
    [self updateMetalDrawableSize];
    if (!mario_party_ios_start(
            romPath.fileSystemRepresentation,
            self.documentsPath.fileSystemRepresentation,
            (__bridge void *)self.view,
            (__bridge void *)metalLayer,
            updateRuntimeStatus)) {
        self.runtimeLaunchStarted = NO;
        [self showImportReadyWithMessage:
            @"The native runtime could not be started. Close and reopen the app."
            isError:YES];
    }
}

- (void)validateROMAtURL:(NSURL *)sourceURL copyIntoApp:(BOOL)copyIntoApp {
    self.importButton.enabled = NO;
    self.importButton.hidden = YES;
    self.statusLabel.textColor = UIColor.whiteColor;
    self.statusLabel.text = copyIntoApp
        ? @"Checking the selected ROM…"
        : @"Checking your saved ROM…";
    self.nextLabel.text = @"This normally takes only a few seconds.";
    [self.importSpinner startAnimating];

    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        BOOL scoped = [sourceURL startAccessingSecurityScopedResource];
        NSError *readError = nil;
        NSNumber *fileSize = nil;
        [sourceURL getResourceValue:&fileSize
            forKey:NSURLFileSizeKey
            error:&readError];
        NSData *selectedData = nil;
        if (fileSize.unsignedLongLongValue > 256ULL * 1024ULL * 1024ULL) {
            readError = [NSError errorWithDomain:@"MarioParty2PadImport"
                code:3
                userInfo:@{NSLocalizedDescriptionKey:
                    @"The selected file is unexpectedly large. Choose the ROM or its ZIP, not a folder or disk image."}];
        } else {
            selectedData = [NSData dataWithContentsOfURL:sourceURL
                options:NSDataReadingMappedIfSafe
                error:&readError];
        }
        NSData *data = selectedData;
        const uint8_t *selectedBytes =
            static_cast<const uint8_t *>(selectedData.bytes);
        const BOOL isZip = selectedData.length >= 4 &&
            selectedBytes[0] == 'P' && selectedBytes[1] == 'K' &&
            selectedBytes[2] == 3 && selectedBytes[3] == 4;
        if (isZip) {
            data = [self supportedROMFromZipURL:sourceURL error:&readError];
        }
        NSString *actualHash = data != nil ? [self sha1ForData:data] : nil;

        NSError *copyError = nil;
        NSString *installedPath = self.canonicalROMPath;
        if (data != nil &&
            [actualHash caseInsensitiveCompare:PARTYPAD_ROM_SHA1] ==
                NSOrderedSame &&
            copyIntoApp) {
            NSFileManager *files = NSFileManager.defaultManager;
            NSURL *destination = [NSURL fileURLWithPath:installedPath];
            NSURL *staging = [NSURL fileURLWithPath:
                [installedPath stringByAppendingString:@".importing"]];
            [files removeItemAtURL:staging error:nil];
            if ([data writeToURL:staging
                    options:NSDataWritingAtomic
                    error:&copyError]) {
                if ([files fileExistsAtPath:installedPath]) {
                    NSURL *resultURL = nil;
                    if (![files replaceItemAtURL:destination
                        withItemAtURL:staging
                        backupItemName:nil
                        options:0
                        resultingItemURL:&resultURL
                        error:&copyError]) {
                        [files removeItemAtURL:staging error:nil];
                    }
                } else if (![files moveItemAtURL:staging
                    toURL:destination
                    error:&copyError]) {
                    [files removeItemAtURL:staging error:nil];
                }

                if (copyError == nil) {
                    [destination setResourceValue:@YES
                        forKey:NSURLIsExcludedFromBackupKey
                        error:nil];
                }
            }
        }

        if (scoped) {
            [sourceURL stopAccessingSecurityScopedResource];
        }

        dispatch_async(dispatch_get_main_queue(), ^{
            if (data == nil) {
                [self showImportReadyWithMessage:
                    readError.localizedDescription.length > 0
                        ? [NSString stringWithFormat:
                            @"That file could not be read: %@", readError.localizedDescription]
                        : @"That file could not be read. Try selecting it again."
                    isError:YES];
                return;
            }
            if ([actualHash caseInsensitiveCompare:PARTYPAD_ROM_SHA1] !=
                NSOrderedSame) {
                [self showImportReadyWithMessage:[NSString stringWithFormat:
                    @"That is not the supported %@ USA ROM. No file was installed.",
                    PARTYPAD_GAME_NAME]
                    isError:YES];
                return;
            }
            if (copyError != nil) {
                [self showImportReadyWithMessage:[NSString stringWithFormat:
                    @"The ROM is correct, but it could not be saved: %@",
                    copyError.localizedDescription]
                    isError:YES];
                return;
            }

            [self startRuntimeWithROMPath:installedPath];
        });
    });
}

- (void)chooseROM {
    UIDocumentPickerViewController *picker =
        [[UIDocumentPickerViewController alloc]
            initForOpeningContentTypes:@[UTTypeData]
            asCopy:NO];
    picker.delegate = self;
    picker.allowsMultipleSelection = NO;
    picker.shouldShowFileExtensions = YES;
    [self presentViewController:picker animated:YES completion:nil];
}

- (void)documentPicker:(UIDocumentPickerViewController *)controller
    didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    (void)controller;
    NSURL *selected = urls.firstObject;
    if (selected != nil) {
        [self validateROMAtURL:selected copyIntoApp:YES];
    }
}

- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)controller {
    (void)controller;
    [self showImportReadyWithMessage:@"No ROM selected."
        isError:NO];
}

- (void)showImportHelp {
    NSString *message = [NSString stringWithFormat:
        @"1. Use your own legally acquired, unmodified %@ USA ROM.\n\n"
         "2. If it was downloaded on this iPad, look in Files → Downloads. If it is on a computer, put it in iCloud Drive, AirDrop it, or transfer it with Finder/Apple Devices.\n\n"
         "3. Tap Choose ROM and select either the .z64 file or the ZIP containing it.\n\n"
         "4. MarioParty2Pad finds and verifies the correct game automatically.\n\n"
         "A wrong file cannot overwrite a working ROM.",
        PARTYPAD_GAME_NAME];
    UIAlertController *alert = [UIAlertController
        alertControllerWithTitle:@"ROM setup help"
        message:message
        preferredStyle:UIAlertControllerStyleAlert];
    [alert addAction:[UIAlertAction actionWithTitle:@"Got it"
        style:UIAlertActionStyleDefault handler:nil]];
    [self presentViewController:alert animated:YES completion:nil];
}

- (void)handleRuntimeStatus:(NSString *)message {
    self.statusLabel.text = message;
    if ([message hasPrefix:@"Starting the real recompiled"]) {
        self.controllerButton.hidden = NO;
        [self.importSpinner stopAnimating];
        [UIView animateWithDuration:0.35
            animations:^{
                self.diagnosticStack.alpha = 0.0;
            }
            completion:^(BOOL finished) {
                (void)finished;
                self.diagnosticStack.hidden = YES;
            }];
    }
}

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

    self.nextLabel = [[UILabel alloc] init];
    self.nextLabel.translatesAutoresizingMaskIntoConstraints = NO;
    self.nextLabel.text = @"Preparing first-launch setup…";
    self.nextLabel.textColor = [UIColor colorWithWhite:0.72 alpha:1.0];
    self.nextLabel.font = [UIFont systemFontOfSize:17.0];
    self.nextLabel.textAlignment = NSTextAlignmentCenter;
    self.nextLabel.numberOfLines = 0;

    self.importButton = [UIButton buttonWithType:UIButtonTypeSystem];
    self.importButton.translatesAutoresizingMaskIntoConstraints = NO;
    UIButtonConfiguration *importConfiguration =
        [UIButtonConfiguration filledButtonConfiguration];
    importConfiguration.title = @"Choose ROM";
    importConfiguration.baseBackgroundColor =
        [UIColor colorWithRed:0.95 green:0.66 blue:0.08 alpha:1.0];
    importConfiguration.baseForegroundColor = UIColor.blackColor;
    importConfiguration.cornerStyle = UIButtonConfigurationCornerStyleLarge;
    importConfiguration.contentInsets = NSDirectionalEdgeInsetsMake(
        15.0, 30.0, 15.0, 30.0);
    self.importButton.configuration = importConfiguration;
    self.importButton.titleLabel.font =
        [UIFont systemFontOfSize:20.0 weight:UIFontWeightBold];
    [self.importButton addTarget:self
        action:@selector(chooseROM)
        forControlEvents:UIControlEventTouchUpInside];
    self.importButton.hidden = YES;

    UIButton *helpButton = [UIButton buttonWithType:UIButtonTypeSystem];
    helpButton.translatesAutoresizingMaskIntoConstraints = NO;
    [helpButton setTitle:@"How do I get my ROM here?" forState:UIControlStateNormal];
    helpButton.tintColor = [UIColor colorWithWhite:0.78 alpha:1.0];
    helpButton.titleLabel.font = [UIFont systemFontOfSize:15.0
        weight:UIFontWeightSemibold];
    [helpButton addTarget:self
        action:@selector(showImportHelp)
        forControlEvents:UIControlEventTouchUpInside];

    self.importSpinner = [[UIActivityIndicatorView alloc]
        initWithActivityIndicatorStyle:UIActivityIndicatorViewStyleLarge];
    self.importSpinner.translatesAutoresizingMaskIntoConstraints = NO;
    self.importSpinner.color =
        [UIColor colorWithRed:1.0 green:0.82 blue:0.18 alpha:1.0];
    self.importSpinner.hidesWhenStopped = YES;

    UIStackView *stack = [[UIStackView alloc]
        initWithArrangedSubviews:@[
            title,
            self.statusLabel,
            self.nextLabel,
            self.importSpinner,
            self.importButton,
            helpButton,
        ]];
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
    self.controllerButton.hidden = YES;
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

    self.documentsPath = NSSearchPathForDirectoriesInDomains(
        NSDocumentDirectory,
        NSUserDomainMask,
        YES).firstObject;
    CAMetalLayer *metalLayer = (CAMetalLayer *)self.view.layer;
    metalLayer.opaque = YES;
    metalLayer.framebufferOnly = NO;
    metalLayer.presentsWithTransaction = NO;
    [self updateMetalDrawableSize];

    NSString *romPath = self.canonicalROMPath;
    if ([NSFileManager.defaultManager fileExistsAtPath:romPath]) {
        [self validateROMAtURL:[NSURL fileURLWithPath:romPath]
            copyIntoApp:NO];
    } else {
        [self showImportReadyWithMessage:@"Choose your game to begin."
            isError:NO];
    }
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
