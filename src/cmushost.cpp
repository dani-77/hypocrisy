#include "cmushost.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <poll.h>
#ifdef __FreeBSD__
#include <sys/types.h>
#include <sys/ioctl.h>
#include <libutil.h>
#include <termios.h>
#else
#include <pty.h>
#endif
#include <sys/wait.h>
#include <unistd.h>
#include <xcb/xcb.h>

int hostCmus()
{
    xcb_connection_t *display = xcb_connect(nullptr, nullptr);
    if (xcb_connection_has_error(display)) {
        std::fputs("hypocrisy: cannot connect to the X server\n", stderr);
        return 1;
    }

    winsize size{24, 80, 0, 0};
    int terminal = -1;
    const pid_t child = forkpty(&terminal, nullptr, nullptr, &size);
    if (child < 0) {
        std::perror("hypocrisy: forkpty");
        return 1;
    }
    if (child == 0) {
        setenv("TERM", "xterm", 1);
        execlp("cmus", "cmus", nullptr);
        _exit(127);
    }

    // cmus stops when nobody reads what it draws.
    pollfd fds[] = {{terminal, POLLIN, 0}, {xcb_get_file_descriptor(display), POLLIN, 0}};
    char buffer[4096];
    for (;;) {
        if (poll(fds, 2, -1) < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        if (fds[0].revents && read(terminal, buffer, sizeof buffer) <= 0)
            break;
        if (fds[1].revents) {
            while (xcb_generic_event_t *event = xcb_poll_for_event(display))
                std::free(event);
            if (xcb_connection_has_error(display))
                break;
        }
    }
    // Hangs up on cmus, which then saves its state and quits.
    close(terminal);
    int status = 0;
    waitpid(child, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}
