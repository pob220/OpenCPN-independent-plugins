// Only used by the display-owning Linux test runner.
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <X11/extensions/XTest.h>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <unistd.h>
int main(int n, char** v) {
  if (n < 2 || !getenv("INDEPENDENT_TEST_DISPLAY") || !getenv("DISPLAY") ||
      std::string(getenv("INDEPENDENT_TEST_DISPLAY")) != getenv("DISPLAY"))
    return 2;
  Display* d = XOpenDisplay(nullptr);
  if (!d) return 3;
  Window root = DefaultRootWindow(d), parent, rr, *children;
  unsigned count;
  std::string cmd = v[1];
  auto click = [&](int x, int y) {
    XTestFakeMotionEvent(d, 0, x, y, 0);
    XTestFakeButtonEvent(d, 1, True, 25);
    XTestFakeButtonEvent(d, 1, False, 25);
  };
  if (cmd == "click" && n == 4) click(atoi(v[2]), atoi(v[3]));
  if (cmd == "icon" && n == 3) {
    auto* im = XGetImage(d, root, 6, 315, 28, 160, AllPlanes, ZPixmap);
    if (!im) return 5;
    for (int row = 0; row < 4; ++row) {
      int hits = 0;
      for (int y = row * 40; y < (row + 1) * 40; ++y)
        for (int x = 0; x < 28; ++x) {
          auto pixel = XGetPixel(im, x, y);
          int r = (pixel >> 16) & 255, g = (pixel >> 8) & 255, b = pixel & 255;
          if (r < 50 &&
              (std::string(v[2]) == "tide" ? r == 15 && g == 78 && b == 111
                                           : r == 24 && g == 106 && b == 89))
            ++hits;
        }
      if (hits > 200) {
        click(26, 345 + row * 40);
        break;
      }
    }
    XDestroyImage(im);
  }
  XQueryTree(d, root, &rr, &parent, &children, &count);
  for (unsigned i = 0; i < count; i++) {
    Window w = children[i];
    XWindowAttributes a;
    XGetWindowAttributes(d, w, &a);
    char* title = nullptr;
    if (a.map_state != IsViewable || !XFetchName(d, w, &title) || !title)
      continue;
    std::string name(title);
    XFree(title);
    if (!name.empty()) printf("%s\n", name.c_str());
    if (n >= 3 && name == v[2]) {
      if (cmd == "move" && n == 5) XMoveWindow(d, w, atoi(v[3]), atoi(v[4]));
      if (cmd == "raise") {
        XTestFakeMotionEvent(d, 0, 520, 180, 0);
        XRaiseWindow(d, w);
        XSetInputFocus(d, w, RevertToParent, CurrentTime);
      }
      if (cmd == "type" && n == 4) {
        XSetInputFocus(d, w, RevertToParent, CurrentTime);
        auto key = [&](KeySym k, bool down) {
          XTestFakeKeyEvent(d, XKeysymToKeycode(d, k), down, 4);
        };
        KeySym select = name == "Select plugin file" ? XK_l : XK_a;
        key(XK_Control_L, true);
        key(select, true);
        key(select, false);
        key(XK_Control_L, false);
        for (char c : std::string(v[3])) {
          bool shift = c == ':' || (c >= 'A' && c <= 'Z');
          if (shift) key(XK_Shift_L, true);
          key(c, true);
          key(c, false);
          if (shift) key(XK_Shift_L, false);
        }
        if (select == XK_l) {
          XSync(d, False);
          usleep(750000);
          key(XK_Return, true);
          key(XK_Return, false);
        }
      }
    }
    if (cmd == "close" && name.find("OpenCPN ") == 0) {
      XEvent ev{};
      ev.xclient.window = w;
      ev.xclient.type = ClientMessage;
      ev.xclient.message_type = XInternAtom(d, "WM_PROTOCOLS", False);
      ev.xclient.format = 32;
      ev.xclient.data.l[0] = XInternAtom(d, "WM_DELETE_WINDOW", False);
      XSendEvent(d, w, False, NoEventMask, &ev);
    }
  }
  if (children) XFree(children);
  XSync(d, False);
  XCloseDisplay(d);
}
