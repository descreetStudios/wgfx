#include "window.hpp"

#if defined(__APPLE__)

#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

void* metal_layer_from_glfw(GLFWwindow* window)
{
	NSWindow* nsWindow = glfwGetCocoaWindow(window);
	if (nsWindow == nil)
		return nullptr;

	NSView* view = [nsWindow contentView];
	if (view == nil)
		return nullptr;

	// VK_EXT_metal_surface presents through a CAMetalLayer attached to the
	// window's content view.
	[view setWantsLayer:YES];
	CAMetalLayer* layer = [CAMetalLayer layer];
	[view setLayer:layer];

#if __has_feature(objc_arc)
	return (__bridge void*)layer;
#else
	return (void*)layer;
#endif
}

#endif // defined(__APPLE__)
