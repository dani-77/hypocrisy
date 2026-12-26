#include "network.h"

#include <QScopeGuard>

#include <algorithm>
#include <cstring>
#include <vector>

#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/sysctl.h>
#include <net/ethernet.h>
#include <net/if.h>
#include <net/if_media.h>
#include <net/route.h>
#include <net80211/ieee80211_ioctl.h>
#include <netinet/in.h>
#include <unistd.h>

using namespace std::chrono_literals;

namespace {
bool isUnspecified(const sockaddr *address)
{
    if (address->sa_family == AF_INET)
        return reinterpret_cast<const sockaddr_in *>(address)->sin_addr.s_addr == INADDR_ANY;
    if (address->sa_family == AF_INET6)
        return IN6_IS_ADDR_UNSPECIFIED(&reinterpret_cast<const sockaddr_in6 *>(address)->sin6_addr);
    return false;
}

// The interface of the default route, or an empty name.
QByteArray defaultInterface(int family)
{
    int mib[] = {CTL_NET, PF_ROUTE, 0, family, NET_RT_DUMP, 0};
    size_t size = 0;
    if (::sysctl(mib, std::size(mib), nullptr, &size, nullptr, 0) != 0)
        return {};
    // Room for routes added in between.
    size += size / 4 + 1024;
    std::vector<char> table(size);
    if (::sysctl(mib, std::size(mib), table.data(), &size, nullptr, 0) != 0)
        return {};
    for (size_t offset = 0; offset + sizeof(rt_msghdr) <= size;) {
        const auto *route = reinterpret_cast<const rt_msghdr *>(table.data() + offset);
        if (route->rtm_msglen == 0)
            break;
        offset += route->rtm_msglen;
        // The destination is the first address. Host routes are never the default one.
        if (!(route->rtm_flags & RTF_UP) || (route->rtm_flags & RTF_HOST) || !(route->rtm_addrs & RTA_DST)
            || !isUnspecified(reinterpret_cast<const sockaddr *>(route + 1)))
            continue;
        // ::/96 and the like, which are only there to be rejected.
        if (route->rtm_flags & (RTF_REJECT | RTF_BLACKHOLE))
            continue;
        char name[IF_NAMESIZE];
        if (::if_indextoname(route->rtm_index, name))
            return name;
    }
    return {};
}

bool request80211(int fd, const QByteArray &interface, int type, void *data, size_t &size)
{
    ieee80211req request{};
    qstrncpy(request.i_name, interface.constData(), sizeof request.i_name);
    request.i_type = type;
    request.i_val = -1;
    request.i_data = data;
    request.i_len = size;
    if (::ioctl(fd, SIOCG80211, &request) != 0)
        return false;
    size = request.i_len;
    return true;
}

QString networkName(int fd, const QByteArray &interface)
{
    char name[IEEE80211_NWID_LEN];
    size_t size = sizeof name;
    return request80211(fd, interface, IEEE80211_IOC_SSID, name, size) ? QString::fromUtf8(name, size) : QString();
}

// In percent, on the scale NetworkManager uses: 100 from -50 dBm up.
int signalStrength(int fd, const QByteArray &interface)
{
    alignas(ieee80211req_sta_req) char buffer[24 * 1024];
    auto *stations = reinterpret_cast<ieee80211req_sta_req *>(buffer);
    // Every station; as a client that is only the access point.
    std::memset(stations->is_u.macaddr, 0xff, IEEE80211_ADDR_LEN);
    size_t size = sizeof buffer;
    if (!request80211(fd, interface, IEEE80211_IOC_STA_INFO, buffer, size)
        || size < offsetof(ieee80211req_sta_req, info) + sizeof(ieee80211req_sta_info))
        return 0;
    // The signal is in half dB above the noise, which some drivers leave at 0.
    const int noise = stations->info[0].isi_noise ? stations->info[0].isi_noise : -95;
    return std::clamp(2 * (stations->info[0].isi_rssi / 2 + noise + 100), 0, 100);
}
}

Network::Network(QObject *parent) : QObject(parent)
{
    connect(&m_timer, &QTimer::timeout, this, &Network::follow);
    m_timer.start(3s);
    follow();
}

void Network::follow()
{
    Kind kind = Offline;
    QString name;
    int strength = 0;

    QByteArray interface = defaultInterface(AF_INET);
    if (interface.isEmpty())
        interface = defaultInterface(AF_INET6);
    const int fd = interface.isEmpty() ? -1 : ::socket(AF_LOCAL, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (fd >= 0) {
        const auto closeSocket = qScopeGuard([fd] { ::close(fd); });
        ifmediareq media{};
        qstrncpy(media.ifm_name, interface.constData(), sizeof media.ifm_name);
        const bool known = ::ioctl(fd, SIOCGIFMEDIA, &media) == 0;
        const bool unplugged = known && (media.ifm_status & IFM_AVALID) && !(media.ifm_status & IFM_ACTIVE);
        if (!unplugged) {
            name = QString::fromUtf8(interface);
            if (known && IFM_TYPE(media.ifm_current) == IFM_IEEE80211) {
                kind = Wireless;
                if (const QString network = networkName(fd, interface); !network.isEmpty())
                    name = network;
                strength = signalStrength(fd, interface);
            } else {
                kind = known && IFM_TYPE(media.ifm_current) == IFM_ETHER ? Wired : Other;
            }
        }
    }

    if (kind == m_kind && name == m_name && strength == m_strength)
        return;
    m_kind = kind;
    m_name = name;
    m_strength = strength;
    emit changed();
}

Network::Kind Network::kind() const
{
    return m_kind;
}

QString Network::name() const
{
    return m_name;
}

int Network::strength() const
{
    return m_strength;
}
