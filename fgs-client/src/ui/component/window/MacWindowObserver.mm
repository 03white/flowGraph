#include "ui/component/window/MacWindowObserver.h"

#include <QWidget>

#import <Cocoa/Cocoa.h>

@interface FGSFullScreenObserver : NSObject {
    void (^_didEnter)(void);
    void (^_willExit)(void);
}
- (instancetype)initWithEnter:(void (^)(void))enter exit:(void (^)(void))exitBlock;
- (void)windowDidEnterFullScreen:(NSNotification *)note;
- (void)windowWillExitFullScreen:(NSNotification *)note;
@end

@implementation FGSFullScreenObserver

- (instancetype)initWithEnter:(void (^)(void))enter exit:(void (^)(void))exitBlock
{
    self = [super init];
    if (self) {
        _didEnter = [enter copy];
        _willExit = [exitBlock copy];
    }
    return self;
}

- (void)dealloc
{
    [[NSNotificationCenter defaultCenter] removeObserver:self];
    [_didEnter release];
    [_willExit release];
    [super dealloc];
}

- (void)windowDidEnterFullScreen:(NSNotification *)note
{
    Q_UNUSED(note)
    if (_didEnter)
        _didEnter();
}

- (void)windowWillExitFullScreen:(NSNotification *)note
{
    Q_UNUSED(note)
    if (_willExit)
        _willExit();
}

@end

struct MacWindowObserver::Impl
{
    FGSFullScreenObserver *observer = nil;
    NSWindow *window = nil;
};

MacWindowObserver::MacWindowObserver(QWidget *windowWidget,
                                     std::function<void()> onDidEnterFullScreen,
                                     std::function<void()> onWillExitFullScreen)
{
    m_impl = new Impl;
    if (!windowWidget)
        return;
    NSView *view = reinterpret_cast<NSView *>(windowWidget->winId());
    NSWindow *window = view ? [view window] : nil;
    m_impl->window = window;
    if (!window)
        return;

    std::function<void()> enterCopy = onDidEnterFullScreen;
    std::function<void()> exitCopy = onWillExitFullScreen;
    m_impl->observer = [[FGSFullScreenObserver alloc]
        initWithEnter:^{
            if (enterCopy)
                enterCopy();
        }
        exit:^{
            if (exitCopy)
                exitCopy();
        }];
    NSNotificationCenter *center = [NSNotificationCenter defaultCenter];
    [center addObserver:m_impl->observer
               selector:@selector(windowDidEnterFullScreen:)
                   name:NSWindowDidEnterFullScreenNotification
                 object:window];
    [center addObserver:m_impl->observer
               selector:@selector(windowWillExitFullScreen:)
                   name:NSWindowWillExitFullScreenNotification
                 object:window];
}

MacWindowObserver::~MacWindowObserver()
{
    if (!m_impl)
        return;
    if (m_impl->observer) {
        [[NSNotificationCenter defaultCenter] removeObserver:m_impl->observer];
        [m_impl->observer release];
    }
    delete m_impl;
    m_impl = nullptr;
}
