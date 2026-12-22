#include "extworkspaces.h"

#include "ext-workspace-v1-client-protocol.h"

#include <algorithm>
#include <cstring>

// The events go to the queue that Qt already reads. Changes to the workspaces
// are applied together, when the manager says that they are complete.
struct ExtWorkspacesEvents {
    using Workspace = ExtWorkspaces::Workspace;

    static Workspace *workspace(void *data) { return static_cast<Workspace *>(data); }
    static ExtWorkspaces *self(void *data) { return static_cast<ExtWorkspaces *>(data); }

    static constexpr ext_workspace_handle_v1_listener handle = {
        .id = [](void *, ext_workspace_handle_v1 *, const char *) {},
        .name = [](void *data, ext_workspace_handle_v1 *, const char *name) {
            workspace(data)->name = QString::fromUtf8(name);
        },
        .coordinates = [](void *data, ext_workspace_handle_v1 *, wl_array *array) {
            const auto *values = static_cast<const quint32 *>(array->data);
            workspace(data)->coordinates = QList<quint32>(values, values + array->size / sizeof(quint32));
        },
        .state = [](void *data, ext_workspace_handle_v1 *, uint32_t state) { workspace(data)->state = state; },
        .capabilities = [](void *, ext_workspace_handle_v1 *, uint32_t) {},
        .removed = [](void *data, ext_workspace_handle_v1 *) { workspace(data)->removed = true; },
    };

    static constexpr ext_workspace_group_handle_v1_listener group = {
        .capabilities = [](void *, ext_workspace_group_handle_v1 *, uint32_t) {},
        .output_enter = [](void *, ext_workspace_group_handle_v1 *, wl_output *) {},
        .output_leave = [](void *, ext_workspace_group_handle_v1 *, wl_output *) {},
        .workspace_enter = [](void *, ext_workspace_group_handle_v1 *, ext_workspace_handle_v1 *) {},
        .workspace_leave = [](void *, ext_workspace_group_handle_v1 *, ext_workspace_handle_v1 *) {},
        .removed = [](void *, ext_workspace_group_handle_v1 *group) { ext_workspace_group_handle_v1_destroy(group); },
    };

    static constexpr ext_workspace_manager_v1_listener manager = {
        .workspace_group = [](void *, ext_workspace_manager_v1 *, ext_workspace_group_handle_v1 *handle) {
            ext_workspace_group_handle_v1_add_listener(handle, &group, nullptr);
        },
        .workspace = [](void *data, ext_workspace_manager_v1 *, ext_workspace_handle_v1 *proxy) {
            auto &added = self(data)->m_workspaces.emplace_back(std::make_unique<Workspace>());
            added->handle = proxy;
            ext_workspace_handle_v1_add_listener(proxy, &handle, added.get());
        },
        .done = [](void *data, ext_workspace_manager_v1 *) { self(data)->apply(); },
        .finished = [](void *data, ext_workspace_manager_v1 *manager) {
            ext_workspace_manager_v1_destroy(manager);
            self(data)->m_manager = nullptr;
        },
    };

    static constexpr wl_registry_listener registry = {
        .global = [](void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t) {
            if (self(data)->m_manager || std::strcmp(interface, ext_workspace_manager_v1_interface.name) != 0)
                return;
            self(data)->m_manager = static_cast<ext_workspace_manager_v1 *>(
                wl_registry_bind(registry, name, &ext_workspace_manager_v1_interface, 1));
            ext_workspace_manager_v1_add_listener(self(data)->m_manager, &manager, data);
        },
        .global_remove = [](void *, wl_registry *, uint32_t) {},
    };
};

ExtWorkspaces::ExtWorkspaces(wl_display *display, QObject *parent) : QObject(parent), m_display(display)
{
    m_registry = wl_display_get_registry(display);
    wl_registry_add_listener(m_registry, &ExtWorkspacesEvents::registry, this);
    wl_display_flush(display);
}

ExtWorkspaces::~ExtWorkspaces()
{
    for (const auto &workspace : m_workspaces)
        ext_workspace_handle_v1_destroy(workspace->handle);
    if (m_manager)
        ext_workspace_manager_v1_destroy(m_manager);
    wl_registry_destroy(m_registry);
}

bool ExtWorkspaces::isActive(const Workspace &workspace)
{
    return workspace.state & EXT_WORKSPACE_HANDLE_V1_STATE_ACTIVE;
}

bool ExtWorkspaces::isUrgent(const Workspace &workspace)
{
    return workspace.state & EXT_WORKSPACE_HANDLE_V1_STATE_URGENT;
}

void ExtWorkspaces::apply()
{
    std::erase_if(m_workspaces, [](const auto &workspace) {
        if (workspace->removed)
            ext_workspace_handle_v1_destroy(workspace->handle);
        return workspace->removed;
    });
    m_visible.clear();
    for (const auto &workspace : m_workspaces) {
        if (!(workspace->state & EXT_WORKSPACE_HANDLE_V1_STATE_HIDDEN))
            m_visible.push_back(workspace.get());
    }
    // Without coordinates, they stay in the order the compositor sent them.
    std::stable_sort(m_visible.begin(), m_visible.end(), [](const Workspace *a, const Workspace *b) {
        return std::lexicographical_compare(a->coordinates.begin(), a->coordinates.end(),
                                            b->coordinates.begin(), b->coordinates.end());
    });
    emit changed();
}

void ExtWorkspaces::activate(int index)
{
    if (!m_manager || index < 0 || index >= int(m_visible.size()))
        return;
    ext_workspace_handle_v1_activate(m_visible[index]->handle);
    ext_workspace_manager_v1_commit(m_manager);
    wl_display_flush(m_display);
}
