// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#include "ui/trusted_connection.h"

#include <cutefish-shell-v1-client-protocol.h>
#include <optional>
#include <unistd.h>
#include <utility>

#include "gpu/egl_context.h"
#include "ui/application.h"
#include "ui/window.h"
#include "wayland/connection.h"
#include "wayland/wayland_window.h"

namespace nord::ui {

std::unique_ptr<TrustedConnection> TrustedConnection::fromFd(int fd)
{
    Application* application = Application::instance();
    if (!application || application->platform() != Application::Platform::Wayland) {
        close(fd);
        return nullptr;
    }
    std::unique_ptr<TrustedConnection> connection(new TrustedConnection);
    connection->m_connection = wayland::Connection::openFd(application->loop(), fd);
    if (!connection->m_connection)
        return nullptr;
    connection->m_gpu = gpu::EglContext::create(connection->m_connection->display());
    if (!connection->m_gpu)
        return nullptr;
    TrustedConnection* self = connection.get();
    connection->m_connection->onOutputsChanged = [self] {
        if (self->onOutputsChanged)
            self->onOutputsChanged();
    };
    return connection;
}

TrustedConnection::~TrustedConnection()
{
    // The GPU context goes before the display it was made on.
    m_gpu.reset();
    m_connection.reset();
}

std::vector<TrustedConnection::Output> TrustedConnection::outputs() const
{
    std::vector<Output> list;
    for (const wayland::Connection::OutputInfo& output : m_connection->outputs())
        list.push_back({output.name, output.position, output.logicalSize});
    return list;
}

bool TrustedConnection::hasShell() const
{
    return m_connection->shell() != nullptr;
}

namespace {

using State = TrustedConnection::DockApplication::State;

std::optional<State> dockState(uint32_t state)
{
    switch (state) {
    case CUTEFISH_DOCK_APPLICATION_V1_STATE_CLOSED: return State::Closed;
    case CUTEFISH_DOCK_APPLICATION_V1_STATE_RUNNING: return State::Running;
    case CUTEFISH_DOCK_APPLICATION_V1_STATE_MINIMIZED: return State::Minimized;
    case CUTEFISH_DOCK_APPLICATION_V1_STATE_FOCUSED: return State::Focused;
    default: return std::nullopt;
    }
}

class TaskWatch final : public TrustedConnection::DockTasks
{
public:
    TaskWatch(wayland::Connection& connection, cutefish_dock_tasks_v1* proxy, IdentifiedChanged changed)
        : m_connection(connection), m_proxy(proxy), m_changed(std::move(changed))
    {
        static constexpr cutefish_dock_tasks_v1_listener listener = {
            [](void* data, cutefish_dock_tasks_v1*, uint32_t token, const char* id, uint32_t state) {
                auto notify = static_cast<TaskWatch*>(data)->m_changed;
                if (auto value = dockState(state))
                    notify(token, id, "", *value);
            },
            [](void* data, cutefish_dock_tasks_v1*,
               uint32_t token, const char* id,
               const char* registrationId, uint32_t state) {
                auto notify = static_cast<TaskWatch*>(data)->m_changed;
                if (auto value = dockState(state))
                    notify(token, id, registrationId, *value);
            }
        };
        cutefish_dock_tasks_v1_add_listener(m_proxy, &listener, this);
        m_connection.flush();
    }

    ~TaskWatch() override { cutefish_dock_tasks_v1_destroy(m_proxy); }

    void activate(uint32_t token) override
    {
        cutefish_dock_tasks_v1_activate(m_proxy, token);
        m_connection.flush();
    }

    void minimize(uint32_t token) override
    {
        cutefish_dock_tasks_v1_minimize(m_proxy, token);
        m_connection.flush();
    }

    void setTarget(uint32_t token, int x, int y, int width, int height) override
    {
        cutefish_dock_tasks_v1_set_target(m_proxy, token, x, y, width, height);
        m_connection.flush();
    }

private:
    wayland::Connection& m_connection;
    cutefish_dock_tasks_v1* m_proxy;
    IdentifiedChanged m_changed;
};

class DockWatch final : public TrustedConnection::DockApplication
{
public:
    DockWatch(wayland::Connection& connection, cutefish_dock_application_v1* proxy,
              std::function<void(State)> changed)
        : m_connection(connection), m_proxy(proxy), m_changed(std::move(changed))
    {
        static constexpr cutefish_dock_application_v1_listener listener = {
            [](void* data, cutefish_dock_application_v1*, uint32_t state) {
                auto notify = static_cast<DockWatch*>(data)->m_changed;
                if (auto value = dockState(state))
                    notify(*value);
            }
        };
        cutefish_dock_application_v1_add_listener(m_proxy, &listener, this);
        m_connection.flush();
    }

    ~DockWatch() override { cutefish_dock_application_v1_destroy(m_proxy); }

    void activate() override
    {
        cutefish_dock_application_v1_activate(m_proxy);
        m_connection.flush();
    }

    void minimize() override
    {
        cutefish_dock_application_v1_minimize(m_proxy);
        m_connection.flush();
    }

private:
    wayland::Connection& m_connection;
    cutefish_dock_application_v1* m_proxy;
    std::function<void(State)> m_changed;
};

} // namespace

std::unique_ptr<TrustedConnection::DockTasks> TrustedConnection::watchDockTasks(
    Window& dock, DockTasks::Changed changed)
{
    if (!changed)
        return nullptr;

    return watchIdentifiedDockTasks(
        dock,
        [notify = std::move(changed)](
            uint32_t token,
            const std::string& appId,
            const std::string&,
            DockApplication::State state) {
            notify(token, appId, state);
        });
}

std::unique_ptr<TrustedConnection::DockTasks>
TrustedConnection::watchIdentifiedDockTasks(
    Window& dock, DockTasks::IdentifiedChanged changed)
{
    auto* shell = m_connection->shell();
    auto* window = dynamic_cast<wayland::WaylandWindow*>(dock.m_platform.get());
    if (!shell || cutefish_shell_v1_get_version(shell) < CUTEFISH_SHELL_V1_GET_DOCK_TASKS_SINCE_VERSION
        || !window || &window->connection() != m_connection.get() || !window->shell()
        || !window->shell()->isDock() || !changed)
        return nullptr;
    auto* proxy = cutefish_shell_v1_get_dock_tasks(shell, window->shell()->surface());
    if (!proxy)
        return nullptr;
    return std::make_unique<TaskWatch>(*m_connection, proxy, std::move(changed));
}

std::unique_ptr<TrustedConnection::DockApplication> TrustedConnection::watchDockApplication(
    const std::string& appId, std::function<void(DockApplication::State)> changed)
{
    auto* shell = m_connection->shell();
    if (!shell || cutefish_shell_v1_get_version(shell) < CUTEFISH_SHELL_V1_GET_DOCK_APPLICATION_SINCE_VERSION
        || appId.empty() || appId.find('\0') != std::string::npos || !changed)
        return nullptr;
    auto* proxy = cutefish_shell_v1_get_dock_application(shell, appId.c_str());
    if (!proxy)
        return nullptr;
    return std::make_unique<DockWatch>(*m_connection, proxy, std::move(changed));
}

} // namespace nord::ui
