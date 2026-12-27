// Needs a display: labelled "gpu" so CI (no GPU/display) skips it. Objective-C++ so it can post real mouse events.
#include <doctest/doctest.h>

#include <variant>
#include <vector>

#include "gengine/platform/window.hh"

#import <Cocoa/Cocoa.h>

namespace {
    NSEvent* mouse_event(NSEventType type, NSString* title) {
        NSWindow* window = nil;
        for (NSWindow* candidate in NSApp.windows) {
            window = [candidate.title isEqualToString:title] ? candidate : window;
        }
        REQUIRE(window != nil);
        return [NSEvent mouseEventWithType:type
                                  location:NSMakePoint(100.0, 100.0)
                             modifierFlags:0
                                 timestamp:NSProcessInfo.processInfo.systemUptime
                              windowNumber:window.windowNumber
                                   context:nil
                               eventNumber:0
                                clickCount:1
                                  pressure:1.0f];
    }

    std::vector<bool> right_button_events(const ge::Window& window) {
        std::vector<bool> out;
        for (const ge::WindowEvent& event : window.events()) {
            if (const auto* button = std::get_if<ge::MouseButtonEvent>(&event)) {
                CHECK(button->button == ge::MouseButton::Right);
                out.push_back(button->down);
            }
        }
        return out;
    }
}  // namespace

TEST_CASE("a close request can be cancelled") {
    auto window = ge::Window::create({.title = "close test", .width = 320, .height = 240});
    REQUIRE(window.has_value());
    (*window)->request_close();
    CHECK((*window)->should_close());
    (*window)->cancel_close();
    CHECK_FALSE((*window)->should_close());
}

TEST_CASE("window_size is in points") {
    auto window = ge::Window::create({.title = "size test", .width = 320, .height = 240});
    REQUIRE(window.has_value());
    CHECK((*window)->window_size().width == 320);
    CHECK((*window)->window_size().height == 240);
}

TEST_CASE("events keep their order within a frame and are cleared by the next poll") {
    auto window = ge::Window::create({.title = "event test", .width = 320, .height = 240});
    REQUIRE(window.has_value());
    (*window)->poll_events();  // start-up events
    [NSApp postEvent:mouse_event(NSEventTypeRightMouseDown, @"event test") atStart:NO];
    [NSApp postEvent:mouse_event(NSEventTypeRightMouseUp, @"event test") atStart:NO];
    (*window)->poll_events();

    const std::vector<bool> right_button = right_button_events(**window);
    REQUIRE(right_button.size() == 2);  // a click inside one frame is not lost
    CHECK(right_button[0]);
    CHECK_FALSE(right_button[1]);
    CHECK((*window)->input().was_pressed(ge::MouseButton::Right));
    CHECK((*window)->input().was_released(ge::MouseButton::Right));

    (*window)->poll_events();
    CHECK(right_button_events(**window).empty());
}

TEST_CASE("an event that arrives between polls is delivered by the next poll") {
    // macOS runs its own event loop inside a file dialog, so callbacks can fire outside poll_events().
    auto window = ge::Window::create({.title = "late event test", .width = 320, .height = 240});
    REQUIRE(window.has_value());
    (*window)->poll_events();
    [NSApp sendEvent:mouse_event(NSEventTypeRightMouseDown, @"late event test")];
    (*window)->poll_events();

    CHECK(right_button_events(**window) == std::vector<bool>{true});
    CHECK((*window)->input().was_pressed(ge::MouseButton::Right));
}
