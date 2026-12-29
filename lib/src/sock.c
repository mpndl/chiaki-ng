// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL

#include <chiaki/sock.h>
#include <chiaki/log.h>
#include <fcntl.h>
#include <string.h>

#ifdef __linux__
#include <sys/socket.h>
#include <netinet/in.h>
#endif

CHIAKI_EXPORT ChiakiErrorCode chiaki_socket_set_nonblock(chiaki_socket_t sock, bool nonblock)
{
#ifdef _WIN32
	u_long nbio = nonblock ? 1 : 0;
	if(ioctlsocket(sock, FIONBIO, &nbio) != NO_ERROR)
		return CHIAKI_ERR_UNKNOWN;
#else
	int flags = fcntl(sock, F_GETFL, 0);
	if(flags == -1)
		return CHIAKI_ERR_UNKNOWN;
	flags = nonblock ? (flags | O_NONBLOCK) : (flags & ~O_NONBLOCK);
	if(fcntl(sock, F_SETFL, flags) == -1)
		return CHIAKI_ERR_UNKNOWN;
#endif
	return CHIAKI_ERR_SUCCESS;
}

CHIAKI_EXPORT void chiaki_socket_apply_qos(chiaki_socket_t sock, bool enabled, ChiakiLog *log, const char *label)
{
#ifdef __linux__
	if(!enabled)
		return;

	struct sockaddr_storage addr;
	socklen_t addr_len = sizeof(addr);
	int family = AF_INET;
	if(getsockname(sock, (struct sockaddr *)&addr, &addr_len) == 0)
		family = addr.ss_family;

	const int tos = 0xB8; // DSCP EF (46 << 2)
	int r;
	if(family == AF_INET6)
	{
		r = setsockopt(sock, IPPROTO_IPV6, IPV6_TCLASS, &tos, sizeof(tos));
		if(r == 0)
			CHIAKI_LOGI(log, "%s socket QoS: IPV6_TCLASS=0xB8 (DSCP EF)", label);
		else
			CHIAKI_LOGW(log, "%s socket QoS: IPV6_TCLASS failed (non-fatal): " CHIAKI_SOCKET_ERROR_FMT,
				label, CHIAKI_SOCKET_ERROR_VALUE);
	}
	else
	{
		r = setsockopt(sock, IPPROTO_IP, IP_TOS, &tos, sizeof(tos));
		if(r == 0)
			CHIAKI_LOGI(log, "%s socket QoS: IP_TOS=0xB8 (DSCP EF)", label);
		else
			CHIAKI_LOGW(log, "%s socket QoS: IP_TOS failed (non-fatal): " CHIAKI_SOCKET_ERROR_FMT,
				label, CHIAKI_SOCKET_ERROR_VALUE);
	}

	const int priority = 6; // WMM AC_VO/AC_VI range, allowed without CAP_NET_ADMIN
	r = setsockopt(sock, SOL_SOCKET, SO_PRIORITY, &priority, sizeof(priority));
	if(r == 0)
		CHIAKI_LOGI(log, "%s socket QoS: SO_PRIORITY=6", label);
	else
		CHIAKI_LOGW(log, "%s socket QoS: SO_PRIORITY failed (non-fatal): " CHIAKI_SOCKET_ERROR_FMT,
			label, CHIAKI_SOCKET_ERROR_VALUE);
#else
	(void)sock;
	(void)enabled;
	(void)log;
	(void)label;
#endif
}