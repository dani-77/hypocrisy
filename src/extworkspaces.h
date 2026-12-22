#pragma once

#include <QFileSystemWatcher>
#include <QList>
#include <QObject>
#include <QString>

#include <memory>
#include <vector>

struct wl_registry;
struct wl_display;
struct ext_workspace_manager_v1;
struct ext_workspace_handle_v1;

// Workspaces on Wayland, through ext-workspace-v1. The groups are ignored: a
// compositor with a set of workspaces for each monitor gets one long list.
class ExtWorkspaces : public QObject
{
    Q_OBJECT

public:
    struct Workspace {
        ext_workspace_handle_v1 *handle = nullptr;
        QString id;
        QString name;
        QList<quint32> coordinates;
        quint32 state = 0;
        bool removed = false;
    };

    explicit ExtWorkspaces(wl_display *display, QObject *parent);
    ~ExtWorkspaces() override;

    // The visible ones, in order. Valid until the next changed().
    const std::vector<const Workspace *> &visible() const { return m_visible; }
    static bool isActive(const Workspace &workspace);
    static bool isUrgent(const Workspace &workspace);
    void activate(int index);
    // Windows in each of the visible ones, or empty if the compositor does not
    // say. The protocol has no such thing: wasp, spitfire and Whiplash write
    // lines of "ID COUNT" to a file.
    QList<int> windowCounts() const { return m_windowCounts; }

signals:
    void changed();

private:
    friend struct ExtWorkspacesEvents;
    void apply();
    void readWindowCounts();

    wl_display *m_display;
    wl_registry *m_registry = nullptr;
    ext_workspace_manager_v1 *m_manager = nullptr;
    std::vector<std::unique_ptr<Workspace>> m_workspaces;
    std::vector<const Workspace *> m_visible;
    QList<int> m_windowCounts;
    QFileSystemWatcher m_watcher;
};
