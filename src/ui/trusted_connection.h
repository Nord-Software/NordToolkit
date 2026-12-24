// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "ui/geometry.h"

namespace nord::ui {

class Window;

namespace gpu {
class EglContext;
}

namespace wayland {
class Connection;
}

// A second Wayland connection the session hands over as a socket descriptor,
// on which the compositor offers the trusted cutefish_shell_v1: the desktop
// window lives there (Window(TrustedConnection&)), everything else on the
// application's own connection. It shares the application's loop, has its
// own GPU context, and goes after every window made on it.
class TrustedConnection
{
public:
    // Takes the descriptor; null when nothing answers on it or the
    // application does not run on Wayland.
    static std::unique_ptr<TrustedConnection> fromFd(int fd);
    ~TrustedConnection();

    TrustedConnection(const TrustedConnection&) = delete;
    TrustedConnection& operator=(const TrustedConnection&) = delete;

    struct Output
    {
        // The wl_output name, which Window::setDesktopRole takes.
        std::string name;
        // In the compositor's global logical coordinates.
        PointF position;
        SizeF logicalSize;
    };
    std::vector<Output> outputs() const;
    // After an output came, went or changed.
    std::function<void()> onOutputsChanged;
    // Whether the compositor offers the shell interface here.
    bool hasShell() const;

    class DockApplication
    {
    public:
        enum class State { Closed, Running, Minimized, Focused };
        virtual ~DockApplication() = default;
        virtual void activate() = 0;
        virtual void minimize() = 0;
    };

    // Reports the initial window state, then changes. No program is run
    // by this interface. The returned watch must go before the connection.
    // Null on a compositor without application tracking.
    std::unique_ptr<DockApplication> watchDockApplication(
        const std::string& appId, std::function<void(DockApplication::State)> changed);

    // Only on a Dock window belonging to this trusted connection. Tokens
    // identify existing windows, never an application to install or launch.
    class DockTasks
    {
    public:
        using Changed = std::function<void(uint32_t, const std::string&, DockApplication::State)>;
        using IdentifiedChanged = std::function<void(
            uint32_t,
            const std::string&,
            const std::string&,
            DockApplication::State)>;

        virtual ~DockTasks() = default;
        virtual void activate(uint32_t token) = 0;
        virtual void minimize(uint32_t token) = 0;
        virtual void setTarget(uint32_t token, int x, int y, int width, int height) = 0;
    };

    // Null for an incompatible compositor. Destroy the watch before this connection.
    std::unique_ptr<DockTasks> watchDockTasks(
        Window& dock, DockTasks::Changed changed);

    // Registration identity is empty for unidentified clients
    // and older compositor versions.
    std::unique_ptr<DockTasks> watchIdentifiedDockTasks(
        Window& dock, DockTasks::IdentifiedChanged changed);

private:
    friend class Window;

    TrustedConnection() = default;

    std::unique_ptr<wayland::Connection> m_connection;
    std::unique_ptr<gpu::EglContext> m_gpu;
};

} // namespace nord::ui
