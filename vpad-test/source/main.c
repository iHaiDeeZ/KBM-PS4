/* vpad-test - GoldHEN BIN payload (PS4 13.52 / 14.0x): adds a virtual DualShock 4 through
 * libScePad's Remote Play path, assigns it to the signed-in user, and presses buttons.
 *
 * Run 4 (in-game test, about 22 s, all logged to klog and /data/vpad-test/log.txt):
 *   1. loads libScePad.sprx into the payload's host process and calls scePadInit
 *   2. scePadVirtualDeviceAddDevice({slot 0, type 0}) - a plain DS4
 *   3. sceMbusBindDeviceWithUserId(device, initial user) - what ShellCore's login manager
 *      does (13.52 SceShellCore 0x5e7696); without it the pad has no user (run 3) and only
 *      the home screen, which merges every device, reads it
 *   4. feeds a neutral pad state every 10 ms, then presses (DawnStation's in-game menu):
 *        t=10 s  L3+R3+L1+L2+R1+R2 (400 ms)  opens the menu
 *        t=13 s  Down   (150 ms)
 *        t=15 s  Up     (150 ms)
 *        t=18 s  Circle (150 ms)  back to the game
 *      and removes the device at t=22 s.
 * Run 9 (current): as run 4's timeline, but right after the bind the real controller is
 * taken off the user (mbus unbind, IPC 0xce110005) and given back at 22 s (bind again).
 * The real controller's id is found in sceMbusDebugGetDeviceInfo's list by matching the
 * virtual pad's own entry (id and user offsets); nothing is unbound unless exactly one
 * other device is on the user.
 *
 * Reverse-engineering notes (libScePad 13.52 == 14.02 code for these calls):
 *   AddDevice(param*, int32 *handle)   ioctl /dev/hid 0xc018482a; param = {u32 slot; u8 type(0..4)}
 *   InsertData(handle, ScePadData*)    ioctl 0x8010482c; reads buttons, sticks, L2/R2,
 *                                      orientation, accel, gyro, touch (bytes 0x00..0x4b)
 *   DeleteDevice(handle)               ioctl 0x8004482b
 *   The handle is the mbus device id (run 3: 656129 = 0xa0301 in ScePsP's device table).
 *   sceMbusBindDeviceWithUserId(u64 device, s32 user): mbus IPC method 0xce110004.
 */
#include "ps4.h"

#define BTN_L3     0x00000002u
#define BTN_R3     0x00000004u
#define BTN_UP     0x00000010u
#define BTN_DOWN   0x00000040u
#define BTN_L2     0x00000100u
#define BTN_R2     0x00000200u
#define BTN_L1     0x00000400u
#define BTN_R1     0x00000800u
#define BTN_CIRCLE 0x00002000u
#define BTN_CROSS  0x00004000u
#define BTN_PS     0x00010000u

#define RUN_MS 75000
#define REBIND_MS 22000 /* the real controller goes back to the user here (swap runs only) */
#define DO_SWAP 0       /* runs 9-10: a payload can't take the real controller off the user */

#define INFO_SIZE 0x18c   /* one device's info from mbus IPC 0xce11003b */
#define INFO_MAX 16       /* the id list (IPC 0xce11003a) holds 16 */

typedef struct {
  int32_t slot;      /* Remote Play: controller slot 0..3 */
  uint8_t type;      /* 0..4; 0 = plain DS4 */
  uint8_t reserved[15];
} VPadParam;         /* Remote Play zeroes 0x14 bytes */

typedef struct {
  uint32_t buttons;            /* 0x00 */
  uint8_t lx, ly, rx, ry;      /* 0x04 */
  uint8_t l2, r2;              /* 0x08 */
  uint8_t pad0[2];             /* 0x0a */
  float orientation[4];        /* 0x0c  x y z w */
  float accel[3];              /* 0x1c */
  float gyro[3];               /* 0x28 */
  uint8_t touch_num;           /* 0x34 */
  uint8_t touch_res[3];
  uint32_t touch_res1;         /* 0x38 */
  struct {
    uint16_t x, y;
    uint8_t id;
    uint8_t res[3];
  } touch[2];                  /* 0x3c */
  uint8_t connected;           /* 0x4c */
  uint8_t pad1[3];
  uint64_t timestamp;          /* 0x50 */
  uint8_t rest[0x28];          /* to 0x80: room for any newer fields */
} VPadData;

static int (*p_padInit)(void);
static int (*p_vdAdd)(const VPadParam *param, int32_t *handle);
static int (*p_vdInsert)(int32_t handle, const VPadData *data);
static int (*p_vdDelete)(int32_t handle);
static int (*p_mbusInit)(void);
static int (*p_mbusBind)(uint64_t device, int32_t user);
static int (*p_mbusUnbind)(uint64_t device);            /* export 8RjBhxgP+28, IPC 0xce110005 */
static int (*p_mbusDevInfo)(uint64_t filter, void *out); /* sceMbusDebugGetDeviceInfo */
static int (*p_usInit)(void *params);
static int (*p_usInitialUser)(int32_t *user);
static int (*p_usLoginList)(int32_t list[4]);

static int g_log = -1;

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

static int same_name(const char *a, const char *b) {
  while (*a && *a == *b) a++, b++;
  return *a == *b;
}

/* handle of an already-loaded module with this name, or -1 */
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

/* a bare name isn't found from ScePartyDaemon (0x80020002, run 1): use the full path */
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

static int32_t signed_in_user(void) {
  int32_t user = -1;
  int r = p_usInitialUser(&user);
  LOG("GetInitialUser -> 0x%08x user 0x%08x\n", r, user);
  if (r != 0) {
    /* not initialized in this process: initialize, and leave it (the daemon may use it) */
    int ri = p_usInit(NULL);
    r = p_usInitialUser(&user);
    LOG("UserService Initialize -> 0x%08x; GetInitialUser -> 0x%08x user 0x%08x\n", ri, r, user);
  }
  int32_t list[4] = {-1, -1, -1, -1};
  int rl = p_usLoginList(list);
  LOG("login list -> 0x%08x: 0x%08x 0x%08x 0x%08x 0x%08x\n", rl, list[0], list[1], list[2], list[3]);
  if ((r != 0 || user == -1) && rl == 0) user = list[0];
  return user;
}

static void neutral(VPadData *d) {
  uint8_t *p = (uint8_t *)d;
  for (unsigned i = 0; i < sizeof(*d); i++) p[i] = 0;
  d->lx = d->ly = d->rx = d->ry = 0x80;
  d->orientation[3] = 1.0f; /* Remote Play's neutral: (0,0,0,1) */
  d->accel[1] = 1.0f;       /* and gravity on Y */
  d->connected = 1;
}

/* DawnStation's menu combo (overlay/menu.c g_comboMask): L3+R3+L1+L2+R1+R2 */
#define DAWN_MENU (BTN_L3 | BTN_R3 | BTN_L1 | BTN_L2 | BTN_R1 | BTN_R2)

/* Run 11: the user turns the real controller off during the first 50 s (quick menu ->
 * Sound/Devices -> Turn Off Device), so the virtual pad is the user's only one. Circle at
 * 50 s closes the quick menu if it stayed open; then run 4's menu sequence from 60 s. */
static uint32_t buttons_at(int ms) {
  if (ms >= 50000 && ms < 50150) return BTN_CIRCLE;
  if (ms >= 60000 && ms < 60400) return DAWN_MENU;
  if (ms >= 63000 && ms < 63150) return BTN_DOWN;
  if (ms >= 65000 && ms < 65150) return BTN_UP;
  if (ms >= 68000 && ms < 68150) return BTN_CIRCLE;
  return 0;
}

/* ---- mbus device list: sceMbusDebugGetDeviceInfo(u64 filter, out) fills
 *      out = {u32 count; u8 info[count][0x18c]} (libSceMbus 0x5aa0) ---- */
#define INFO_BYTES (4 + INFO_MAX * INFO_SIZE)
static uint8_t *g_info; /* mmap'd: a raw BIN carries no .bss, so keep big buffers off it */

static uint32_t rd32(const uint8_t *p) {
  return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void log_hex(const char *tag, const uint8_t *p, int n) {
  for (int i = 0; i < n; i += 16) {
    char line[80];
    int k = 0;
    for (int j = 0; j < 16 && i + j < n; j++) {
      static const char hx[] = "0123456789abcdef";
      line[k++] = hx[p[i + j] >> 4];
      line[k++] = hx[p[i + j] & 15];
      line[k++] = (j == 7) ? '-' : ' ';
    }
    line[k] = 0;
    LOG("%s +%03x: %s\n", tag, i, line);
  }
}

/* returns the device count (0 on failure) and logs every entry */
static uint32_t list_devices(const char *when) {
  static const uint64_t filters[] = {0, 1, 2};
  for (unsigned f = 0; f < sizeof(filters) / sizeof(filters[0]); f++) {
    uint8_t *p = g_info;
    for (unsigned i = 0; i < INFO_BYTES; i++) p[i] = 0;
    int r = p_mbusDevInfo(filters[f], g_info);
    uint32_t count = rd32(g_info);
    LOG("[%s] DebugGetDeviceInfo(filter %lu) -> 0x%08x, %u devices\n", when, filters[f], r, count);
    if (r != 0 || count == 0) continue;
    if (count > INFO_MAX) count = INFO_MAX;
    for (uint32_t e = 0; e < count; e++) {
      char tag[24];
      snprintf_s(tag, sizeof(tag), "  dev%u", e);
      log_hex(tag, g_info + 4 + e * INFO_SIZE, 0x40);
    }
    return count;
  }
  return 0;
}

/* a hex device id from a small file (the PC writes it from the klog's ScePsP device table,
 * because sceMbusDebugGetDeviceInfo answers 0x809b0005 here, run 9b); 0 when absent */
static uint32_t read_hex_file(const char *path) {
  int fd = open(path, O_RDONLY, 0);
  if (fd < 0) return 0;
  char buf[32];
  int n = (int)read(fd, buf, sizeof(buf) - 1);
  close(fd);
  if (n <= 0) return 0;
  buf[n] = 0;
  uint32_t v = 0;
  for (char *p = buf; *p; p++) {
    char c = *p;
    if (c == 'x' || c == 'X') {
      v = 0;
      continue;
    }
    int dgt = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
    if (dgt < 0) break;
    v = v * 16 + (uint32_t)dgt;
  }
  return v;
}

/* The real controller's device id: learn the id and user offsets from the virtual pad's own
 * entry, then take the one other entry on the same user. 0 when not exactly one. */
static uint32_t find_other_device(uint32_t count, uint32_t ours, uint32_t user) {
  int mine = -1, id_off = -1, user_off = -1;
  for (uint32_t e = 0; e < count && mine < 0; e++) {
    const uint8_t *en = g_info + 4 + e * INFO_SIZE;
    for (int o = 0; o + 4 <= INFO_SIZE; o += 4)
      if (rd32(en + o) == ours) {
        mine = (int)e;
        id_off = o;
        break;
      }
  }
  if (mine < 0) {
    LOG("our device 0x%x is not in the list\n", ours);
    return 0;
  }
  const uint8_t *me = g_info + 4 + mine * INFO_SIZE;
  for (int o = 0; o + 4 <= INFO_SIZE; o += 4)
    if (rd32(me + o) == user) {
      user_off = o;
      break;
    }
  LOG("ours is dev%d: id at +0x%x, user at +0x%x\n", mine, id_off, user_off);
  if (user_off < 0) return 0;
  uint32_t found = 0, pad_like = 0;
  int n = 0, n_pad = 0;
  for (uint32_t e = 0; e < count; e++) {
    if ((int)e == mine) continue;
    const uint8_t *en = g_info + 4 + e * INFO_SIZE;
    if (rd32(en + user_off) == user) {
      uint32_t id = rd32(en + id_off);
      found = id;
      n++;
      /* pads seen so far: DS4 0x80300, virtual 0x?0301 (byte 1 = 3, low byte a small port);
       * the other device ScePsP opens, 0x2030e (type 16), has low byte 0x0e */
      int pad = ((id >> 8) & 0xff) == ((ours >> 8) & 0xff) && (id & 0xff) < 8;
      if (pad) {
        pad_like = id;
        n_pad++;
      }
      LOG("dev%u is on the user too: id 0x%x%s\n", e, id, pad ? " (pad-like)" : "");
    }
  }
  if (n == 1) return found;
  return n_pad == 1 ? pad_like : 0;
}

int _main(struct thread *td) {
  UNUSED(td);
  initKernel();
  initLibc();
  initPthread();
  initSysUtil();

  char fw[8];
  for (int i = 0; i < 8; i++) fw[i] = 0;
  get_firmware_string(fw);

  mkdir("/data/vpad-test", 0777);
  g_log = open("/data/vpad-test/log.txt", O_WRONLY | O_CREAT | O_TRUNC, 0644);
  LOG("vpad-test 11: start, fw %s (%u)\n", fw, (unsigned)get_firmware());

  int pad = load_module("libScePad.sprx", "/system/common/lib/libScePad.sprx");
  int mbus = load_module("libSceMbus.sprx", "/system/common/lib/libSceMbus.sprx");
  int us = load_module("libSceUserService.sprx", "/system/common/lib/libSceUserService.sprx");
  if (pad < 0 || mbus < 0 || us < 0) {
    printf_notification("vpad-test: could not load pad 0x%08x mbus 0x%08x user 0x%08x", pad, mbus, us);
    goto out;
  }
  getFunctionAddressByName(pad, "scePadInit", &p_padInit);
  getFunctionAddressByName(pad, "scePadVirtualDeviceAddDevice", &p_vdAdd);
  getFunctionAddressByName(pad, "scePadVirtualDeviceInsertData", &p_vdInsert);
  getFunctionAddressByName(pad, "scePadVirtualDeviceDeleteDevice", &p_vdDelete);
  getFunctionAddressByName(mbus, "sceMbusInit", &p_mbusInit);
  getFunctionAddressByName(mbus, "sceMbusBindDeviceWithUserId", &p_mbusBind);
  getFunctionAddressByName(mbus, "sceMbusDebugGetDeviceInfo", &p_mbusDevInfo);
  if (p_mbusBind) {
    /* the unbind export has no known name: it sits 0x30 after the bind one (13.52 libSceMbus
     * 0x3680 / 0x36b0); only use it when its first bytes are the expected ones */
    static const uint8_t bind_head[10] = {0x55, 0x48, 0x89, 0xe5, 0x41, 0x56, 0x53, 0x41, 0x89, 0xf6};
    static const uint8_t unbind_head[10] = {0x55, 0x48, 0x89, 0xe5, 0x53, 0x50, 0x48, 0x89, 0xfb, 0xe8};
    const uint8_t *b = (const uint8_t *)p_mbusBind;
    int ok = 1;
    for (int i = 0; i < 10; i++)
      if (b[i] != bind_head[i] || b[0x30 + i] != unbind_head[i]) ok = 0;
    if (ok) p_mbusUnbind = (void *)(b + 0x30);
    LOG("unbind at %p: %s\n", (void *)(b + 0x30), ok ? "bytes match" : "bytes differ, not used");
    if (!p_mbusDevInfo && ok) {
      /* sceMbusDebugGetDeviceInfo is in libSceMbus's library F and doesn't resolve by name
       * (run 9a): it's at 0x5aa0, i.e. bind + 0x2420; check its first 20 bytes */
      static const uint8_t info_head[20] = {0x55, 0x48, 0x89, 0xe5, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55,
                                            0x41, 0x54, 0x53, 0x48, 0x81, 0xec, 0xe8, 0x01, 0x00, 0x00};
      const uint8_t *f = b + (0x5aa0 - 0x3680);
      int same = 1;
      for (int i = 0; i < 20; i++)
        if (f[i] != info_head[i]) same = 0;
      if (same) p_mbusDevInfo = (void *)f;
      LOG("device info at %p: %s\n", (void *)f, same ? "bytes match" : "bytes differ, not used");
    }
  }
  getFunctionAddressByName(us, "sceUserServiceInitialize", &p_usInit);
  getFunctionAddressByName(us, "sceUserServiceGetInitialUser", &p_usInitialUser);
  getFunctionAddressByName(us, "sceUserServiceGetLoginUserIdList", &p_usLoginList);
  if (!p_padInit || !p_vdAdd || !p_vdInsert || !p_vdDelete || !p_mbusInit || !p_mbusBind ||
      !p_mbusUnbind || !p_mbusDevInfo || !p_usInit || !p_usInitialUser || !p_usLoginList) {
    LOG("missing: pad %p %p %p %p mbus %p %p user %p %p %p\n", p_padInit, p_vdAdd, p_vdInsert,
        p_vdDelete, p_mbusInit, p_mbusBind, p_usInit, p_usInitialUser, p_usLoginList);
    printf_notification("vpad-test: a needed system call is missing here");
    goto out;
  }

  int32_t user = signed_in_user();

  int r = p_padInit();
  LOG("scePadInit -> 0x%08x\n", r);

  VPadParam prm;
  uint8_t *pp = (uint8_t *)&prm;
  for (unsigned i = 0; i < sizeof(prm); i++) pp[i] = 0;
  prm.slot = 0;
  prm.type = 0; /* Remote Play's type 4 is refused outside a Remote Play session (run 2) */

  int32_t handle[2] = {-1, -1};
  r = p_vdAdd(&prm, handle);
  LOG("AddDevice(slot 0, type 0) -> 0x%08x handle %d (0x%x)\n", r, handle[0], handle[0]);
  if (r != 0) {
    printf_notification("vpad-test: AddDevice failed 0x%08x\nLog: /data/vpad-test/log.txt", r);
    goto out;
  }
  int32_t h = handle[0];

  VPadData d;
  neutral(&d);
  r = p_vdInsert(h, &d);
  LOG("first InsertData -> 0x%08x\n", r);
  sceKernelUsleep(500000);

  int rm = p_mbusInit();
  int rb = p_mbusBind((uint64_t)(uint32_t)h, user);
  LOG("sceMbusInit -> 0x%08x; BindDeviceWithUserId(0x%x, 0x%08x) -> 0x%08x\n", rm, h, user, rb);

  /* take the real controller off the user, so the virtual pad is the only one */
  uint32_t real = 0;
  int ru = -1;
  g_info = mmap(NULL, 0x2000, PROT_READ | PROT_WRITE, MAP_ANONYMOUS | MAP_PRIVATE, -1, 0);
  if (g_info == (void *)-1) g_info = NULL;
  if (DO_SWAP && rb == 0) {
    uint32_t count = g_info ? list_devices("before") : 0;
    real = count ? find_other_device(count, (uint32_t)h, (uint32_t)user) : 0;
    if (!real) {
      uint32_t f = read_hex_file("/data/vpad-test/real.txt");
      /* a pad id (byte 1 = 3, as 0x80300 and the virtual 0x?0301) that isn't ours */
      int sane = f && f != (uint32_t)h && ((f >> 8) & 0xff) == 3;
      LOG("real controller id from /data/vpad-test/real.txt: 0x%x (%s)\n", f, sane ? "used" : "not used");
      if (sane) real = f;
    }
    if (real) {
      /* run 9c: the 0xce110005 export returned 0 but the DS4 kept its user (no OWNERCHG):
       * bind it to "no user" (0xffffffff, what ScePsP's table shows for unassigned devices) */
      ru = p_mbusBind((uint64_t)real, (int32_t)0xffffffff);
      LOG("Bind(0x%x, 0xffffffff) -> 0x%08x\n", real, ru);
      list_devices("after unbind");
    } else {
      LOG("no single other device on the user: the real controller stays\n");
    }
  }
  if (DO_SWAP)
    printf_notification("vpad-test: pad 0x%x on user 0x%08x (bind 0x%08x).\nReal controller 0x%x off the user: 0x%08x. Menu combo in 10 s.",
                        h, user, rb, real, ru);
  else
    printf_notification("vpad-test: pad 0x%x on your user (bind 0x%08x).\nTurn your controller off now. Menu combo at 1:00.", h, rb);

  uint32_t last = 0;
  int errors = 0;
  int rebound = 0;
  for (int ms = 0; ms < RUN_MS; ms += 10) {
    if (real && !rebound && ms >= REBIND_MS) {
      int rr = p_mbusBind((uint64_t)real, user);
      LOG("t=%d ms: rebind real 0x%x to 0x%08x -> 0x%08x\n", ms, real, user, rr);
      rebound = 1;
      list_devices("after rebind");
    }
    neutral(&d);
    d.buttons = buttons_at(ms);
    if (d.buttons & BTN_L2) d.l2 = 0xff; /* triggers are analog too */
    if (d.buttons & BTN_R2) d.r2 = 0xff;
    if (d.buttons != last) {
      LOG("t=%5d ms buttons 0x%08x\n", ms, d.buttons);
      last = d.buttons;
    }
    r = p_vdInsert(h, &d);
    if (r != 0 && errors++ < 5) LOG("InsertData t=%d -> 0x%08x\n", ms, r);
    sceKernelUsleep(10000);
  }

  r = p_vdDelete(h);
  LOG("DeleteDevice -> 0x%08x, InsertData errors %d\n", r, errors);
  printf_notification("vpad-test: done (bind 0x%08x, %d insert errors).", rb, errors);

out:
  LOG("vpad-test: end\n");
  if (g_log >= 0) close(g_log);
  return 0;
}
