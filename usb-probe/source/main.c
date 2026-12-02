/* usb-probe - GoldHEN BIN payload (PS4 13.52): can a payload take a USB keyboard and mouse away
 * from the system and read them? Read-only toward the game; about 35 s.
 *
 *   1. sceUsbdInit + GetDeviceList: logs every USB device (VID:PID, class) and its interfaces
 *      (class/subclass/protocol, interrupt IN endpoints)
 *   2. for each HID interface with an interrupt IN endpoint (keyboards: protocol 1, mice: 2, and
 *      other HID, which gaming mice and keyboards often use): open, log KernelDriverActive,
 *      DetachKernelDriver, ClaimInterface, and the HID report descriptor (GET_DESCRIPTOR 0x22)
 *   3. 30 s of InterruptTransfer reads; every report that differs from the previous one is logged
 *      (up to 800 lines), and a count per interface
 *   4. ReleaseInterface, AttachKernelDriver (gives them back to the system), Close
 *
 * libSceUsbd is FreeBSD's libusb 1.0 under sce names (13.52 libSceUsbd exports all of
 * Claim/Release/KernelDriverActive/Detach/AttachKernelDriver). Log: /data/kbm/usb-probe.txt + klog.
 */
#include "ps4.h"

static int g_log = -1;
static int g_lines = 0;

#define LOG(...)                                                    \
  do {                                                              \
    char _b[512];                                                   \
    int _n = snprintf_s(_b, sizeof(_b), __VA_ARGS__);               \
    if (_n > 0) {                                                   \
      if (_n > (int)sizeof(_b) - 1) _n = (int)sizeof(_b) - 1;       \
      syscall(601, 7, _b, 0);                                       \
      if (g_log >= 0) write(g_log, _b, _n);                         \
    }                                                               \
  } while (0)

/* ---- libSceUsbd (libusb 1.0 names with sce prefixes); p_ so they don't clash with usb.h ---- */
static int (*p_init)(void);
static ssize_t (*p_getList)(libusb_device ***list);
static void (*p_freeList)(libusb_device **list, int unref);
static int (*p_devDesc)(libusb_device *dev, libusb_device_descriptor *d);
static int (*p_activeCfg)(libusb_device *dev, struct libusb_config_descriptor **cfg);
static void (*p_freeCfg)(struct libusb_config_descriptor *cfg);
static uint8_t (*p_bus)(libusb_device *dev);
static uint8_t (*p_addr)(libusb_device *dev);
static int (*p_open)(libusb_device *dev, libusb_device_handle **h);
static void (*p_close)(libusb_device_handle *h);
static int (*p_kdActive)(libusb_device_handle *h, int iface);
static int (*p_kdDetach)(libusb_device_handle *h, int iface);
static int (*p_kdAttach)(libusb_device_handle *h, int iface);
static int (*p_claim)(libusb_device_handle *h, int iface);
static int (*p_release)(libusb_device_handle *h, int iface);
static int (*p_control)(libusb_device_handle *h, uint8_t type, uint8_t req, uint16_t val, uint16_t idx,
                        unsigned char *data, uint16_t len, unsigned int timeout);
static int (*p_interrupt)(libusb_device_handle *h, unsigned char ep, unsigned char *data, int len,
                          int *got, unsigned int timeout);

static int same_name(const char *a, const char *b) {
  while (*a && *a == *b) a++, b++;
  return *a == *b;
}

static int find_loaded(const char *name) {
  int ids[256];
  int count = 0;
  if (getLoadedModules(ids, 256, &count) != 0) return -1;
  for (int i = 0; i < count && i < 256; i++) {
    struct moduleInfo mi;
    uint8_t *p = (uint8_t *)&mi;
    for (unsigned j = 0; j < sizeof(mi); j++) p[j] = 0;
    if (getModuleInfo(ids[i], &mi) != 0) continue;
    mi.name[31] = 0;
    if (same_name(mi.name, name)) return ids[i];
  }
  return -1;
}

/* a bare name isn't found from ScePartyDaemon (vpad-test run 1): use the full path */
static int load_module(const char *name, const char *path) {
  int mod = find_loaded(name);
  if (mod >= 0) {
    LOG("%s already loaded: 0x%x\n", name, mod);
    return mod;
  }
  mod = sceKernelLoadStartModule(path, 0, NULL, 0, NULL, NULL);
  LOG("load %s -> 0x%x\n", path, mod);
  return mod;
}

static void log_hex(const char *tag, const uint8_t *p, int n) {
  static const char hx[] = "0123456789abcdef";
  for (int i = 0; i < n; i += 32) {
    char line[100];
    int k = 0;
    for (int j = 0; j < 32 && i + j < n; j++) {
      line[k++] = hx[p[i + j] >> 4];
      line[k++] = hx[p[i + j] & 15];
      if ((j & 3) == 3) line[k++] = ' ';
    }
    line[k] = 0;
    LOG("%s+%03x: %s\n", tag, i, line);
  }
}

#define MAX_T 6
typedef struct {
  libusb_device_handle *h;
  int iface;
  uint8_t ep;
  uint16_t mps;
  uint8_t proto;
  uint16_t vid, pid;
  int detached, claimed;
  uint32_t reports, changes;
  int errors;
  uint8_t last[64];
  int lastLen;
} Target;

static Target g_t[MAX_T];
static int g_nt = 0;

static const char *proto_name(uint8_t sub, uint8_t proto) {
  if (sub == 1 && proto == 1) return "boot keyboard";
  if (sub == 1 && proto == 2) return "boot mouse";
  return "HID";
}

int _main(struct thread *td) {
  UNUSED(td);
  initKernel();
  initLibc();
  initPthread();
  initSysUtil();

  mkdir("/data/kbm", 0777);
  g_log = open("/data/kbm/usb-probe.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  LOG("usb-probe 1: start\n");

  int usb = load_module("libSceUsbd.sprx", "/system/common/lib/libSceUsbd.sprx");
  if (usb < 0) {
    printf_notification("usb-probe: could not load libSceUsbd (0x%08x)", usb);
    goto out;
  }
#define R(var, name) getFunctionAddressByName(usb, name, &var)
  R(p_init, "sceUsbdInit");
  R(p_getList, "sceUsbdGetDeviceList");
  R(p_freeList, "sceUsbdFreeDeviceList");
  R(p_devDesc, "sceUsbdGetDeviceDescriptor");
  R(p_activeCfg, "sceUsbdGetActiveConfigDescriptor");
  R(p_freeCfg, "sceUsbdFreeConfigDescriptor");
  R(p_bus, "sceUsbdGetBusNumber");
  R(p_addr, "sceUsbdGetDeviceAddress");
  R(p_open, "sceUsbdOpen");
  R(p_close, "sceUsbdClose");
  R(p_kdActive, "sceUsbdKernelDriverActive");
  R(p_kdDetach, "sceUsbdDetachKernelDriver");
  R(p_kdAttach, "sceUsbdAttachKernelDriver");
  R(p_claim, "sceUsbdClaimInterface");
  R(p_release, "sceUsbdReleaseInterface");
  R(p_control, "sceUsbdControlTransfer");
  R(p_interrupt, "sceUsbdInterruptTransfer");
#undef R
  if (!p_init || !p_getList || !p_freeList || !p_devDesc || !p_activeCfg || !p_freeCfg || !p_bus ||
      !p_addr || !p_open || !p_close || !p_kdActive || !p_kdDetach || !p_kdAttach || !p_claim ||
      !p_release || !p_control || !p_interrupt) {
    LOG("a libSceUsbd call didn't resolve\n");
    printf_notification("usb-probe: a USB call is missing here");
    goto out;
  }

  int r = p_init();
  LOG("sceUsbdInit -> 0x%08x\n", r);

  libusb_device **list = NULL;
  ssize_t n = p_getList(&list);
  LOG("GetDeviceList -> %ld\n", (long)n);
  if (n <= 0 || !list) {
    printf_notification("usb-probe: no USB devices (%ld)", (long)n);
    goto out;
  }

  int kb = 0, mouse = 0;
  for (ssize_t i = 0; i < n; i++) {
    libusb_device *dev = list[i];
    libusb_device_descriptor dd;
    uint8_t *pd = (uint8_t *)&dd;
    for (unsigned j = 0; j < sizeof(dd); j++) pd[j] = 0;
    int rd = p_devDesc(dev, &dd);
    LOG("dev %ld: bus %u addr %u  %04x:%04x class %u  (desc 0x%x)\n", (long)i, p_bus(dev), p_addr(dev),
        dd.idVendor, dd.idProduct, dd.bDeviceClass, rd);
    struct libusb_config_descriptor *cfg = NULL;
    int rc = p_activeCfg(dev, &cfg);
    if (rc != 0 || !cfg) {
      LOG("  no active config (0x%x)\n", rc);
      continue;
    }
    libusb_device_handle *h = NULL;
    for (int k = 0; k < cfg->bNumInterfaces; k++) {
      const struct libusb_interface *itf = &cfg->interface[k];
      if (itf->num_altsetting < 1) continue;
      const struct libusb_interface_descriptor *id = &itf->altsetting[0];
      LOG("  iface %u: class %u sub %u proto %u, %u endpoints\n", id->bInterfaceNumber, id->bInterfaceClass,
          id->bInterfaceSubClass, id->bInterfaceProtocol, id->bNumEndpoints);
      uint8_t ep = 0;
      uint16_t mps = 0;
      for (int e = 0; e < id->bNumEndpoints; e++) {
        const struct libusb_endpoint_descriptor *ed = &id->endpoint[e];
        LOG("    ep 0x%02x attr 0x%02x max %u interval %u\n", ed->bEndpointAddress, ed->bmAttributes,
            ed->wMaxPacketSize, ed->bInterval);
        if ((ed->bEndpointAddress & 0x80) && (ed->bmAttributes & 3) == 3 && !ep) {
          ep = ed->bEndpointAddress;
          mps = ed->wMaxPacketSize;
        }
      }
      if (id->bInterfaceClass != LIBUSB_CLASS_HID || !ep || g_nt >= MAX_T) continue;
      if (dd.idVendor == 0x054c) { /* Sony: a DualShock 4 on a cable is HID too; never take it */
        LOG("  Sony device: left to the system\n");
        continue;
      }
      if (!h) {
        int ro = p_open(dev, &h);
        LOG("  open -> 0x%x\n", ro);
        if (ro != 0) {
          h = NULL;
          break;
        }
      }
      Target *t = &g_t[g_nt++];
      t->h = h;
      t->iface = id->bInterfaceNumber;
      t->ep = ep;
      t->mps = mps > 64 ? 64 : mps;
      t->proto = id->bInterfaceProtocol;
      t->vid = dd.idVendor;
      t->pid = dd.idProduct;
      if (id->bInterfaceSubClass == 1 && t->proto == 1) kb++;
      if (id->bInterfaceSubClass == 1 && t->proto == 2) mouse++;

      int ka = p_kdActive(h, t->iface);
      int kd = p_kdDetach(h, t->iface);
      t->detached = kd == 0;
      int cl = p_claim(h, t->iface);
      t->claimed = cl == 0;
      LOG("  -> target %d (%s): kernel driver active 0x%x, detach 0x%x, claim 0x%x\n", g_nt - 1,
          proto_name(id->bInterfaceSubClass, t->proto), ka, kd, cl);

      uint8_t rep[512];
      int rl = p_control(h, 0x81, 6, 0x2200, (uint16_t)t->iface, rep, sizeof(rep), 1000);
      LOG("  report descriptor -> %d bytes\n", rl);
      if (rl > 0) log_hex("  rd", rep, rl > 256 ? 256 : rl);
    }
    p_freeCfg(cfg);
  }

  printf_notification("usb-probe: %d keyboard, %d mouse interfaces, %d HID in all.\nType and move the mouse now, for 30 s.",
                      kb, mouse, g_nt);

  uint64_t start = sceKernelGetProcessTime() / 1000; /* microseconds -> ms */
  for (;;) {
    uint64_t now = sceKernelGetProcessTime() / 1000;
    if (now - start >= 30000) break;
    int any = 0;
    for (int i = 0; i < g_nt; i++) {
      Target *t = &g_t[i];
      if (!t->h) continue;
      any = 1;
      uint8_t buf[64];
      int got = 0;
      int ri = p_interrupt(t->h, t->ep, buf, t->mps, &got, 4);
      if (ri == 0 && got > 0) {
        t->reports++;
        int diff = got != t->lastLen;
        for (int j = 0; j < got && !diff; j++) diff = buf[j] != t->last[j];
        if (diff) {
          t->changes++;
          for (int j = 0; j < got; j++) t->last[j] = buf[j];
          t->lastLen = got;
          if (g_lines < 800) {
            char tag[32];
            snprintf_s(tag, sizeof(tag), "t%d %5lu ms ", i, (unsigned long)(now - start));
            log_hex(tag, buf, got);
            g_lines++;
          }
        }
      } else if (ri != 0 && ri != LIBUSB_ERROR_TIMEOUT && t->errors++ < 5) {
        LOG("t%d read -> 0x%x (got %d)\n", i, ri, got);
      }
    }
    if (!any) break;
  }

  for (int i = 0; i < g_nt; i++) {
    Target *t = &g_t[i];
    LOG("target %d %04x:%04x iface %d ep 0x%02x proto %u: %u reports, %u changes, %d errors\n", i, t->vid,
        t->pid, t->iface, t->ep, t->proto, t->reports, t->changes, t->errors);
    int rr = t->claimed ? p_release(t->h, t->iface) : 0;
    int ra = t->detached ? p_kdAttach(t->h, t->iface) : 0;
    LOG("  release 0x%x, give back to the system 0x%x\n", rr, ra);
  }
  for (int i = 0; i < g_nt; i++) /* one handle per device: close it once */
    if (g_t[i].h) {
      libusb_device_handle *h = g_t[i].h;
      for (int j = i; j < g_nt; j++)
        if (g_t[j].h == h) g_t[j].h = NULL;
      p_close(h);
    }
  p_freeList(list, 1);

  {
    uint32_t total = 0;
    for (int i = 0; i < g_nt; i++) total += g_t[i].reports;
    printf_notification("usb-probe: done, %u reports read.\nLog: /data/kbm/usb-probe.txt", total);
  }

out:
  LOG("usb-probe: end\n");
  if (g_log >= 0) close(g_log);
  return 0;
}
