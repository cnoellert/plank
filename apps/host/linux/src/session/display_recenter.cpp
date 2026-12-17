/**
 * @file src/session/display_recenter.cpp
 * @brief Finish a centered virtual display restore as the X11 session user.
 */
#include "../plank_topology.h"

#include <memory>
#include <string>
#include <unistd.h>
#include <X11/Xlib.h>
#include <X11/extensions/Xrandr.h>

namespace {
  // Never enable a connector, change the timing, or select a different CRTC.
  bool recenter(Display *display, std::string_view canvas, std::string_view mode) {
    const int screen = DefaultScreen(display);
    const Window root = RootWindow(display, screen);
    const int width = DisplayWidth(display, screen), height = DisplayHeight(display, screen);
    const auto size = plank::topology::virtual_mode_size(mode);
    if (size.width <= 0 || size.height <= 0 || width < size.width || height < size.height ||
        width > plank::topology::maximum_virtual_canvas_width || height > 2160 ||
        std::to_string(width) + "x" + std::to_string(height) != canvas) return false;
    const int dx = width - size.width, dy = height - size.height;
    if ((!dx && !dy) || dx % 2 || dy % 2) return false;

    std::unique_ptr<XRRScreenResources, decltype(&XRRFreeScreenResources)> resources(
      XRRGetScreenResourcesCurrent(display, root), XRRFreeScreenResources);
    const RROutput primary = XRRGetOutputPrimary(display, root);
    if (!resources || !primary) return false;
    std::unique_ptr<XRROutputInfo, decltype(&XRRFreeOutputInfo)> output(
      XRRGetOutputInfo(display, resources.get(), primary), XRRFreeOutputInfo);
    if (!output || !output->crtc || output->connection != RR_Connected ||
        !output->name || std::string_view(output->name, output->nameLen) != "DP-0") return false;

    using crtc_ptr = std::unique_ptr<XRRCrtcInfo, decltype(&XRRFreeCrtcInfo)>;
    crtc_ptr active(nullptr, XRRFreeCrtcInfo);
    for (int i = 0; i < resources->ncrtc; ++i) {
      const RRCrtc id = resources->crtcs[i];
      crtc_ptr info(XRRGetCrtcInfo(display, resources.get(), id), XRRFreeCrtcInfo);
      if (!info) return false;
      if (id == output->crtc) active = std::move(info);
      else if (info->mode || info->noutput) return false;
    }
    if (!active || !active->mode || active->x || active->y || active->rotation != RR_Rotate_0 ||
        active->noutput != 1 || active->outputs[0] != primary ||
        active->width != static_cast<unsigned>(size.width) ||
        active->height != static_cast<unsigned>(size.height)) return false;

    return XRRSetCrtcConfig(display, resources.get(), output->crtc, resources->timestamp,
                            dx / 2, dy / 2, active->mode, active->rotation,
                            active->outputs, active->noutput) == RRSetConfigSuccess;
  }
} // namespace

int main(int argc, char **argv) {
  if (argc != 3 || !getuid() || !geteuid()) return 2;
  std::unique_ptr<Display, decltype(&XCloseDisplay)> display(XOpenDisplay(nullptr), XCloseDisplay);
  return display && recenter(display.get(), argv[1], argv[2]) ? 0 : 1;
}
