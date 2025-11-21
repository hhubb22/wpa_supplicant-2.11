/*
 * MACsec dummy driver (control-plane only)
 *
 * This driver implements the MACsec driver callbacks required by the
 * IEEE 802.1X-2010 KaY/MKA control plane, but does not program any dataplane
 * (SecY/SC/SA) state. It only logs the operations and maintains minimal
 * in-memory PN shadow state so that the control plane can proceed.
 *
 * This is useful for validating that the control-plane can fetch events and
 * invoke the expected callbacks, before integrating a real SDK/IPC dataplane.
 *
 * Copyright (c) 2024, project contributors
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include "includes.h"
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <net/if.h>
#include <inttypes.h>
#include <fcntl.h>
#include <errno.h>
#include <unistd.h>
#include <stdarg.h>
#ifdef __linux__
#include <netpacket/packet.h>
#include <net/if_arp.h>
#include <net/if.h>
#endif /* __linux__ */

#include "utils/common.h"
#include "utils/eloop.h"
#include "common/eapol_common.h"
#include "pae/ieee802_1x_kay.h"
#include "driver.h"
#include "driver_wired_common.h"

#define DRV_PREFIX "macsec_dummy: "

#define SCISTR MACSTR "::%hx"
#define SCI2STR(addr, port) MAC2STR(addr), htons(port)
#define MACSEC_DUMMY_EVENT_SOCK "/run/macsec.sock"
#define MACSEC_DUMMY_EVENT_MAX 512

/*
 * Minimal SA state to shadow PN values per (SCI, AN, direction).
 * This lets KAY's get/set PN calls behave consistently even without a dataplane.
 */
struct sa_state {
    struct dl_list list; /* linked into drv->sa_list */
    u64 sci;             /* mka_sci_u64 */
    u8 an;               /* association number */
    bool is_tx;          /* true for TX SA, false for RX SA */
    u32 pn;              /* next PN for TX; lowest PN for RX */
};

struct macsec_dummy_data {
    struct driver_wired_common_data common; /* for PF_PACKET multicast mgmt */

    char ifname[IFNAMSIZ + 1];
    int use_pae_group_addr;

    /* shadow config flags for status/introspection */
    bool controlled_port_enabled;
    bool protect_frames;
    bool encrypt;
    bool replay_protect;
    u32 replay_window;
    u64 cipher_suite;
    u8 offload; /* 0=OFF, 1=PHY, 2=MAC */

    u8 encoding_sa;      /* last enabled TX AN */
    bool encoding_sa_set;

    int event_sock; /* UNIX seqpacket socket for emitting driver events */

    struct dl_list sa_list; /* sa_state list */
};

static void macsec_dummy_close_event_sock(struct macsec_dummy_data *drv)
{
    if (drv->event_sock < 0)
        return;

    close(drv->event_sock);
    drv->event_sock = -1;
}


static int macsec_dummy_event_sock_connect(struct macsec_dummy_data *drv)
{
    struct sockaddr_un addr;
    int flags;

    if (drv->event_sock >= 0)
        return 0;

    drv->event_sock = socket(AF_UNIX, SOCK_SEQPACKET, 0);
    if (drv->event_sock < 0) {
        wpa_printf(MSG_ERROR, DRV_PREFIX "event socket create failed: %s",
                   strerror(errno));
        return -1;
    }

    flags = fcntl(drv->event_sock, F_GETFD);
    if (flags >= 0)
        (void) fcntl(drv->event_sock, F_SETFD, flags | FD_CLOEXEC);

    os_memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    if (os_strlen(MACSEC_DUMMY_EVENT_SOCK) >= sizeof(addr.sun_path)) {
        wpa_printf(MSG_ERROR, DRV_PREFIX "event socket path too long");
        macsec_dummy_close_event_sock(drv);
        return -1;
    }
    os_strlcpy(addr.sun_path, MACSEC_DUMMY_EVENT_SOCK, sizeof(addr.sun_path));

    if (connect(drv->event_sock, (struct sockaddr *) &addr, sizeof(addr)) < 0) {
        wpa_printf(MSG_DEBUG, DRV_PREFIX "event socket connect failed: %s",
                   strerror(errno));
        macsec_dummy_close_event_sock(drv);
        return -1;
    }

    return 0;
}


static void macsec_dummy_send_event(struct macsec_dummy_data *drv,
                                    const char *event, const char *fmt, ...)
{
    char buf[MACSEC_DUMMY_EVENT_MAX];
    int res, len;
    va_list ap;
    int flags = 0;

#ifdef MSG_NOSIGNAL
    flags = MSG_NOSIGNAL;
#endif

    if (!drv || !event)
        return;

    if (macsec_dummy_event_sock_connect(drv) < 0)
        return;

    res = os_snprintf(buf, sizeof(buf), "event=%s if=%s", event,
                      drv->ifname);
    if (os_snprintf_error(sizeof(buf), res))
        return;
    len = res;

    if (fmt && fmt[0]) {
        if (len + 1 >= (int) sizeof(buf))
            return;
        buf[len++] = ' ';

        va_start(ap, fmt);
        res = vsnprintf(buf + len, sizeof(buf) - len, fmt, ap);
        va_end(ap);
        if (res < 0 || res >= (int) sizeof(buf) - len)
            return;
        len += res;
    }

    if (send(drv->event_sock, buf, len, flags) < 0) {
        wpa_printf(MSG_DEBUG, DRV_PREFIX "event send failed: %s",
                   strerror(errno));
        macsec_dummy_close_event_sock(drv);
    }
}


static struct sa_state * sa_lookup(struct macsec_dummy_data *drv,
                                   bool is_tx, u64 sci, u8 an)
{
    struct sa_state *s;
    dl_list_for_each(s, &drv->sa_list, struct sa_state, list) {
        if (s->sci == sci && s->an == an && s->is_tx == is_tx)
            return s;
    }
    return NULL;
}


static struct sa_state * sa_get_or_create(struct macsec_dummy_data *drv,
                                          bool is_tx, u64 sci, u8 an)
{
    struct sa_state *s = sa_lookup(drv, is_tx, sci, an);
    if (s)
        return s;

    s = os_zalloc(sizeof(*s));
    if (!s)
        return NULL;
    s->sci = sci;
    s->an = an;
    s->is_tx = is_tx;
    s->pn = 1; /* default starting PN */
    dl_list_add(&drv->sa_list, &s->list);
    return s;
}


static void sa_remove_dir(struct macsec_dummy_data *drv, bool is_tx, u64 sci)
{
    struct sa_state *s, *n;
    dl_list_for_each_safe(s, n, &drv->sa_list, struct sa_state, list) {
        if (s->sci == sci && s->is_tx == is_tx) {
            dl_list_del(&s->list);
            os_free(s);
        }
    }
}


static void sa_remove_one(struct macsec_dummy_data *drv, bool is_tx,
                          u64 sci, u8 an)
{
    struct sa_state *s = sa_lookup(drv, is_tx, sci, an);
    if (!s)
        return;
    dl_list_del(&s->list);
    os_free(s);
}


static void sa_remove_all(struct macsec_dummy_data *drv)
{
    struct sa_state *s, *n;
    dl_list_for_each_safe(s, n, &drv->sa_list, struct sa_state, list) {
        dl_list_del(&s->list);
        os_free(s);
    }
}


static void macsec_dummy_wpa_deinit(void *priv)
{
    struct macsec_dummy_data *drv = priv;
    macsec_dummy_send_event(drv, "deinit", NULL);
    macsec_dummy_close_event_sock(drv);
    sa_remove_all(drv);
    driver_wired_deinit_common(&drv->common);
    os_free(drv);
}


static void * macsec_dummy_wpa_init(void *ctx, const char *ifname)
{
    struct macsec_dummy_data *drv;

    drv = os_zalloc(sizeof(*drv));
    if (!drv)
        return NULL;

    drv->event_sock = -1;

    if (driver_wired_init_common(&drv->common, ifname, ctx) < 0) {
        os_free(drv);
        return NULL;
    }

    os_strlcpy(drv->ifname, ifname, sizeof(drv->ifname));
    dl_list_init(&drv->sa_list);

    wpa_printf(MSG_INFO, DRV_PREFIX "init: ifname=%s", drv->ifname);
    macsec_dummy_send_event(drv, "init", NULL);
    return drv;
}


/*
 * MACsec callbacks: only log and maintain minimal PN/cfg state.
 */

static int macsec_dummy_macsec_init(void *priv, struct macsec_init_params *p)
{
    struct macsec_dummy_data *drv = priv;
    wpa_printf(MSG_INFO, DRV_PREFIX
               "macsec_init(if=%s) always_include_sci=%d use_es=%d use_scb=%d",
               drv->ifname, p ? p->always_include_sci : false,
               p ? p->use_es : false, p ? p->use_scb : false);
    macsec_dummy_send_event(drv, "macsec_init",
                            "include_sci=%d use_es=%d use_scb=%d",
                            p ? p->always_include_sci : 0,
                            p ? p->use_es : 0,
                            p ? p->use_scb : 0);
    return 0;
}


static int macsec_dummy_macsec_deinit(void *priv)
{
    struct macsec_dummy_data *drv = priv;
    wpa_printf(MSG_INFO, DRV_PREFIX "macsec_deinit(if=%s)", drv->ifname);
    macsec_dummy_send_event(drv, "macsec_deinit", NULL);
    return 0;
}


static int macsec_dummy_get_capability(void *priv, enum macsec_cap *cap)
{
    struct macsec_dummy_data *drv = priv;
    /* Advertise both integrity and confidentiality to allow SHOULD_ENCRYPT */
    if (!cap)
        return -1;
    *cap = MACSEC_CAP_INTEG_AND_CONF;
    wpa_printf(MSG_INFO, DRV_PREFIX "get_capability -> INTEG_AND_CONF");
    macsec_dummy_send_event(drv, "get_capability", "cap=%d", *cap);
    return 0;
}


static int macsec_dummy_enable_protect_frames(void *priv, bool enabled)
{
    struct macsec_dummy_data *drv = priv;
    drv->protect_frames = enabled;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "protect_frames=%d", enabled);
    macsec_dummy_send_event(drv, "enable_protect_frames", "enabled=%d",
                            enabled);
    return 0;
}


static int macsec_dummy_enable_encrypt(void *priv, bool enabled)
{
    struct macsec_dummy_data *drv = priv;
    drv->encrypt = enabled;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "encrypt=%d", enabled);
    macsec_dummy_send_event(drv, "enable_encrypt", "enabled=%d", enabled);
    return 0;
}


static int macsec_dummy_set_replay_protect(void *priv, bool enabled,
                                           u32 window)
{
    struct macsec_dummy_data *drv = priv;
    drv->replay_protect = enabled;
    drv->replay_window = window;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "replay_protect=%d window=%u",
               enabled, window);
    macsec_dummy_send_event(drv, "set_replay_protect",
                            "enabled=%d window=%u", enabled, window);
    return 0;
}


static int macsec_dummy_set_offload(void *priv, u8 offload)
{
    struct macsec_dummy_data *drv = priv;
    drv->offload = offload;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "offload=%u", offload);
    macsec_dummy_send_event(drv, "set_offload", "offload=%u", offload);
    return 0;
}


static int macsec_dummy_set_current_cipher_suite(void *priv, u64 cs)
{
    struct macsec_dummy_data *drv = priv;
    drv->cipher_suite = cs;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "cipher_suite=0x%016" PRIx64, cs);
    macsec_dummy_send_event(drv, "set_cipher_suite",
                            "cipher_suite=0x%016" PRIx64, cs);
    return 0;
}


static int macsec_dummy_enable_controlled_port(void *priv, bool enabled)
{
    struct macsec_dummy_data *drv = priv;
    drv->controlled_port_enabled = enabled;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "controlled_port=%d", enabled);
    macsec_dummy_send_event(drv, "enable_controlled_port", "enabled=%d",
                            enabled);
    return 0;
}


static int macsec_dummy_get_receive_lowest_pn(void *priv, struct receive_sa *sa)
{
    struct macsec_dummy_data *drv = priv;
    u64 sci = mka_sci_u64(&sa->sc->sci);
    struct sa_state *s = sa_get_or_create(drv, false, sci, sa->an);
    if (!s)
        return -1;
    sa->lowest_pn = s->pn;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "get_rx_lowest_pn: AN=%u SCI=0x%016"
               PRIx64 " -> %u", sa->an, sci, sa->lowest_pn);
    macsec_dummy_send_event(drv, "get_rx_lowest_pn",
                            "an=%u sci=0x%016" PRIx64 " pn=%u",
                            sa->an, sci, sa->lowest_pn);
    return 0;
}


static int macsec_dummy_set_receive_lowest_pn(void *priv, struct receive_sa *sa)
{
    struct macsec_dummy_data *drv = priv;
    u64 sci = mka_sci_u64(&sa->sc->sci);
    struct sa_state *s = sa_get_or_create(drv, false, sci, sa->an);
    if (!s)
        return -1;
    s->pn = sa->next_pn;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "set_rx_lowest_pn: AN=%u SCI=0x%016"
               PRIx64 " pn=%u", sa->an, sci, s->pn);
    macsec_dummy_send_event(drv, "set_rx_lowest_pn",
                            "an=%u sci=0x%016" PRIx64 " pn=%u",
                            sa->an, sci, s->pn);
    return 0;
}


static int macsec_dummy_get_transmit_next_pn(void *priv, struct transmit_sa *sa)
{
    struct macsec_dummy_data *drv = priv;
    u64 sci = mka_sci_u64(&sa->sc->sci);
    struct sa_state *s = sa_get_or_create(drv, true, sci, sa->an);
    if (!s)
        return -1;
    sa->next_pn = s->pn;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "get_tx_next_pn: AN=%u SCI=0x%016"
               PRIx64 " -> %u", sa->an, sci, sa->next_pn);
    macsec_dummy_send_event(drv, "get_tx_next_pn",
                            "an=%u sci=0x%016" PRIx64 " pn=%u",
                            sa->an, sci, sa->next_pn);
    return 0;
}


static int macsec_dummy_set_transmit_next_pn(void *priv, struct transmit_sa *sa)
{
    struct macsec_dummy_data *drv = priv;
    u64 sci = mka_sci_u64(&sa->sc->sci);
    struct sa_state *s = sa_get_or_create(drv, true, sci, sa->an);
    if (!s)
        return -1;
    s->pn = sa->next_pn;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "set_tx_next_pn: AN=%u SCI=0x%016"
               PRIx64 " pn=%u", sa->an, sci, s->pn);
    macsec_dummy_send_event(drv, "set_tx_next_pn",
                            "an=%u sci=0x%016" PRIx64 " pn=%u",
                            sa->an, sci, s->pn);
    return 0;
}


static int macsec_dummy_create_receive_sc(void *priv, struct receive_sc *sc,
                                          unsigned int conf_offset,
                                          int validation)
{
    struct macsec_dummy_data *drv = priv;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "%s: create_receive_sc -> " SCISTR
               " (conf_offset=%u validation=%d)",
               drv->ifname, SCI2STR(sc->sci.addr, sc->sci.port),
               conf_offset, validation);
    macsec_dummy_send_event(drv, "create_receive_sc",
                            "sci=" SCISTR " conf_offset=%u validation=%d",
                            SCI2STR(sc->sci.addr, sc->sci.port),
                            conf_offset, validation);
    /* nothing to do */
    return 0;
}


static int macsec_dummy_delete_receive_sc(void *priv, struct receive_sc *sc)
{
    struct macsec_dummy_data *drv = priv;
    u64 sci = mka_sci_u64(&sc->sci);
    wpa_printf(MSG_DEBUG, DRV_PREFIX "%s: delete_receive_sc -> " SCISTR,
               drv->ifname, SCI2STR(sc->sci.addr, sc->sci.port));
    sa_remove_dir(drv, false, sci);
    macsec_dummy_send_event(drv, "delete_receive_sc", "sci=" SCISTR,
                            SCI2STR(sc->sci.addr, sc->sci.port));
    return 0;
}


static int macsec_dummy_create_receive_sa(void *priv, struct receive_sa *sa)
{
    struct macsec_dummy_data *drv = priv;
    u64 sci = mka_sci_u64(&sa->sc->sci);
    (void) sa_get_or_create(drv, false, sci, sa->an);
    wpa_printf(MSG_DEBUG, DRV_PREFIX "%s: create_receive_sa -> AN=%u on "
               SCISTR, drv->ifname, sa->an,
               SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    macsec_dummy_send_event(drv, "create_receive_sa",
                            "an=%u sci=" SCISTR, sa->an,
                            SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    return 0;
}


static int macsec_dummy_delete_receive_sa(void *priv, struct receive_sa *sa)
{
    struct macsec_dummy_data *drv = priv;
    u64 sci = mka_sci_u64(&sa->sc->sci);
    sa_remove_one(drv, false, sci, sa->an);
    wpa_printf(MSG_DEBUG, DRV_PREFIX "%s: delete_receive_sa -> AN=%u on "
               SCISTR, drv->ifname, sa->an,
               SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    macsec_dummy_send_event(drv, "delete_receive_sa",
                            "an=%u sci=" SCISTR, sa->an,
                            SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    return 0;
}


static int macsec_dummy_enable_receive_sa(void *priv, struct receive_sa *sa)
{
    struct macsec_dummy_data *drv = priv;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "%s: enable_receive_sa -> AN=%u on "
               SCISTR, drv->ifname, sa->an,
               SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    macsec_dummy_send_event(drv, "enable_receive_sa",
                            "an=%u sci=" SCISTR, sa->an,
                            SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    return 0;
}


static int macsec_dummy_disable_receive_sa(void *priv, struct receive_sa *sa)
{
    struct macsec_dummy_data *drv = priv;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "%s: disable_receive_sa -> AN=%u on "
               SCISTR, drv->ifname, sa->an,
               SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    macsec_dummy_send_event(drv, "disable_receive_sa",
                            "an=%u sci=" SCISTR, sa->an,
                            SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    return 0;
}


static int macsec_dummy_create_transmit_sc(void *priv, struct transmit_sc *sc,
                                           unsigned int conf_offset)
{
    struct macsec_dummy_data *drv = priv;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "%s: create_transmit_sc -> " SCISTR
               " (conf_offset=%u)", drv->ifname,
               SCI2STR(sc->sci.addr, sc->sci.port), conf_offset);
    macsec_dummy_send_event(drv, "create_transmit_sc",
                            "sci=" SCISTR " conf_offset=%u",
                            SCI2STR(sc->sci.addr, sc->sci.port),
                            conf_offset);
    return 0;
}


static int macsec_dummy_delete_transmit_sc(void *priv, struct transmit_sc *sc)
{
    struct macsec_dummy_data *drv = priv;
    u64 sci = mka_sci_u64(&sc->sci);
    sa_remove_dir(drv, true, sci);
    wpa_printf(MSG_DEBUG, DRV_PREFIX "%s: delete_transmit_sc -> " SCISTR,
               drv->ifname, SCI2STR(sc->sci.addr, sc->sci.port));
    macsec_dummy_send_event(drv, "delete_transmit_sc", "sci=" SCISTR,
                            SCI2STR(sc->sci.addr, sc->sci.port));
    return 0;
}


static int macsec_dummy_create_transmit_sa(void *priv, struct transmit_sa *sa)
{
    struct macsec_dummy_data *drv = priv;
    u64 sci = mka_sci_u64(&sa->sc->sci);
    (void) sa_get_or_create(drv, true, sci, sa->an);
    wpa_printf(MSG_DEBUG, DRV_PREFIX "%s: create_transmit_sa -> AN=%u on "
               SCISTR, drv->ifname, sa->an,
               SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    macsec_dummy_send_event(drv, "create_transmit_sa",
                            "an=%u sci=" SCISTR, sa->an,
                            SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    return 0;
}


static int macsec_dummy_delete_transmit_sa(void *priv, struct transmit_sa *sa)
{
    struct macsec_dummy_data *drv = priv;
    u64 sci = mka_sci_u64(&sa->sc->sci);
    sa_remove_one(drv, true, sci, sa->an);
    wpa_printf(MSG_DEBUG, DRV_PREFIX "%s: delete_transmit_sa -> AN=%u on "
               SCISTR, drv->ifname, sa->an,
               SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    macsec_dummy_send_event(drv, "delete_transmit_sa",
                            "an=%u sci=" SCISTR, sa->an,
                            SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    return 0;
}


static int macsec_dummy_enable_transmit_sa(void *priv, struct transmit_sa *sa)
{
    struct macsec_dummy_data *drv = priv;
    drv->encoding_sa_set = true;
    drv->encoding_sa = sa->an;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "%s: enable_transmit_sa -> AN=%u on "
               SCISTR, drv->ifname, sa->an,
               SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    macsec_dummy_send_event(drv, "enable_transmit_sa",
                            "an=%u sci=" SCISTR, sa->an,
                            SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    return 0;
}


static int macsec_dummy_disable_transmit_sa(void *priv, struct transmit_sa *sa)
{
    struct macsec_dummy_data *drv = priv;
    wpa_printf(MSG_DEBUG, DRV_PREFIX "%s: disable_transmit_sa -> AN=%u on "
               SCISTR, drv->ifname, sa->an,
               SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    macsec_dummy_send_event(drv, "disable_transmit_sa",
                            "an=%u sci=" SCISTR, sa->an,
                            SCI2STR(sa->sc->sci.addr, sa->sc->sci.port));
    return 0;
}


static int macsec_dummy_status(void *priv, char *buf, size_t buflen)
{
    struct macsec_dummy_data *drv = priv;
    int res;
    char *pos = buf, *end = buf + buflen;

    res = os_snprintf(pos, end - pos,
                      "ifname=%s\n"
                      "controlled_port=%d\n"
                      "protect_frames=%d\n"
                      "encrypt=%d\n"
                      "replay_protect=%d\n"
                      "replay_window=%u\n"
                      "cipher_suite=0x%016" PRIx64 "\n"
                      "offload=%u\n",
                      drv->ifname,
                      drv->controlled_port_enabled,
                      drv->protect_frames,
                      drv->encrypt,
                      drv->replay_protect,
                      drv->replay_window,
                      drv->cipher_suite,
                      drv->offload);
    if (os_snprintf_error(end - pos, res))
        return pos - buf;
    pos += res;
    macsec_dummy_send_event(drv, "status",
                            "controlled_port=%d protect_frames=%d encrypt=%d "
                            "replay_protect=%d replay_window=%u "
                            "cipher_suite=0x%016" PRIx64 " offload=%u "
                            "encoding_set=%d encoding_an=%u",
                            drv->controlled_port_enabled,
                            drv->protect_frames,
                            drv->encrypt,
                            drv->replay_protect,
                            drv->replay_window,
                            drv->cipher_suite,
                            drv->offload,
                            drv->encoding_sa_set,
                            drv->encoding_sa);
    return pos - buf;
}


const struct wpa_driver_ops wpa_driver_macsec_dummy_ops = {
    .name = "macsec_dummy",
    .desc = "MACsec dummy driver (control-plane only)",
    .get_ssid = driver_wired_get_ssid,
    .get_bssid = driver_wired_get_bssid,
    .get_capa = driver_wired_get_capa,
    .init = macsec_dummy_wpa_init,
    .deinit = macsec_dummy_wpa_deinit,

    /* MACsec/KAY control-plane hooks */
    .macsec_init = macsec_dummy_macsec_init,
    .macsec_deinit = macsec_dummy_macsec_deinit,
    .macsec_get_capability = macsec_dummy_get_capability,
    .enable_protect_frames = macsec_dummy_enable_protect_frames,
    .enable_encrypt = macsec_dummy_enable_encrypt,
    .set_replay_protect = macsec_dummy_set_replay_protect,
    .set_offload = macsec_dummy_set_offload,
    .set_current_cipher_suite = macsec_dummy_set_current_cipher_suite,
    .enable_controlled_port = macsec_dummy_enable_controlled_port,
    .get_receive_lowest_pn = macsec_dummy_get_receive_lowest_pn,
    .set_receive_lowest_pn = macsec_dummy_set_receive_lowest_pn,
    .get_transmit_next_pn = macsec_dummy_get_transmit_next_pn,
    .set_transmit_next_pn = macsec_dummy_set_transmit_next_pn,
    .create_receive_sc = macsec_dummy_create_receive_sc,
    .delete_receive_sc = macsec_dummy_delete_receive_sc,
    .create_receive_sa = macsec_dummy_create_receive_sa,
    .delete_receive_sa = macsec_dummy_delete_receive_sa,
    .enable_receive_sa = macsec_dummy_enable_receive_sa,
    .disable_receive_sa = macsec_dummy_disable_receive_sa,
    .create_transmit_sc = macsec_dummy_create_transmit_sc,
    .delete_transmit_sc = macsec_dummy_delete_transmit_sc,
    .create_transmit_sa = macsec_dummy_create_transmit_sa,
    .delete_transmit_sa = macsec_dummy_delete_transmit_sa,
    .enable_transmit_sa = macsec_dummy_enable_transmit_sa,
    .disable_transmit_sa = macsec_dummy_disable_transmit_sa,

    .status = macsec_dummy_status,
};
