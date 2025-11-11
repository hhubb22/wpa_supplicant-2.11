# MACsec 控制面/数据面分离方案（wpa_supplicant + ASIC SDK via IPC）

本文是为“ASIC 厂商提供 SDK 负责 MACsec 数据面、wpa_supplicant 负责 KAY/MKA 控制面”的集成方案笔记。目标是尽量少改 wpa_supplicant 主体，仅在 `src/drivers` 下新增一个极薄的驱动适配层，通过 Unix 域套接字把 MACsec 回调请求转发到现有交换机操作系统机制，由其调用 `lcmgr`/SDK 完成 SecY/SC/SA 配置。

- 读者对象：驱动/系统开发者
- 关键词：wpa_supplicant、MACsec、MKA/KAY、SecY、SC/SA、PN、EAPOL bypass、Unix Domain Socket、IPC、SDK/lcmgr

---

## 1. 背景与目标

- 背景：
  - wpa_supplicant/hostapd 自带 MACsec 控制面（IEEE 802.1X-2010 MKA/KAY），通过驱动回调接口配置数据面（SecY/SC/SA）。
  - Linux 内核已提供 MACsec 模块，`src/drivers/driver_macsec_linux.c` 通过 generic netlink 调用内核；QCA 另有硬件 offload 例子 `driver_macsec_qca.c`。
  - 现有 ASIC 厂商提供 SDK/lcmgr 可直接配置数据面（更高性能/特性），希望复用 wpa_supplicant 的控制面（认证/密钥分发/滚动）。
- 目标：
  - 新增一个“薄”driver wrapper：把 KAY 的 .macsec_* 回调以 IPC 形式下发给本机守护进程（或现有 OS 机制），由后者调用 lcmgr/SDK 完成配置。
  - 尽量不改动 wpa_supplicant 主体；EAPOL 仍由 wpa_supplicant 用 PF_PACKET 收发；硬件侧配置 EAPOL bypass。
  - 回调语义保持同步（请求-应答），保证 KAY 时序与状态一致。

---

## 2. 总体架构

```
+----------------------+          Unix Domain Socket           +----------------------+
|  wpa_supplicant      |    AF_UNIX / SOCK_SEQPACKET / IPC     |  macsec-cp-agent     |
|  (MKA/KAY 控制面)     |<------------------------------------->|  (现有 OS 机制/守护进程) |
|  src/pae/...         |     请求：macsec_* 操作 + 参数         |  调用 lcmgr/SDK        |
|  src/drivers/...     |     应答：status + 可选数据           |  配置ASIC数据面(SecY) |
|  driver_macsec_sdk.c |                                       +----------------------+
|  PF_PACKET: EAPOL    |-----> 硬件需配置 EAPOL bypass -----> ASIC/驱动/硬件
+----------------------+                                        （数据面）
```

- 控制面：wpa_supplicant 完整保留（MKA/KAY）；我们新增 `driver_macsec_sdk.c` 实现 `struct wpa_driver_ops` 的 MACsec 回调，内部做 IPC。
- 数据面：`macsec-cp-agent` 守护进程调用 `lcmgr`/SDK 实际创建/删除 SecY/SC/SA、配置 TCI、CO、重放保护、密钥、PN 等。
- EAPOL：由 wpa_supplicant 通过 PF_PACKET 收发（`ETH_P_PAE`），硬件需对 `0x888e` 上下行做 bypass，避免 EAPOL 被 MACsec 加解密影响。

参考实现：
- Linux 内核版：`src/drivers/driver_macsec_linux.c`
- QCA 硬件 offload：`src/drivers/driver_macsec_qca.c`
- 回调接口定义：`src/drivers/driver.h`（搜索 `macsec_`）
- MKA/KAY 上层：`src/pae/ieee802_1x_kay.h` 与同目录源文件
- 配置样例：`wpa_supplicant/wpa_supplicant.conf`（内含 MACsec + EAP/PSK 示例）

---

## 3. wpa_driver_ops 的 MACsec 回调（需要实现/转发）

驱动层需实现（或按需子集）：

- 端口/能力
  - `macsec_init(void *priv, struct macsec_init_params *params)`
  - `macsec_deinit(void *priv)`
  - `macsec_get_capability(void *priv, enum macsec_cap *cap)`（一般返回 `MACSEC_CAP_INTEG_AND_CONF`）
  - `enable_controlled_port(void *priv, bool enabled)`（接入门控，等效“端口up/down”）
  - `enable_protect_frames(void *priv, bool enabled)`（完整性保护）
  - `enable_encrypt(void *priv, bool enabled)`（加密标志，完整性-only vs 机密性+完整性）
  - `set_replay_protect(void *priv, bool enabled, u32 window)`（重放保护窗口）
  - `set_current_cipher_suite(void *priv, u64 cs)`（GCM-128/256 等）
  - `set_offload(void *priv, u8 offload)`（0=OFF，1=PHY，2=MAC；据硬件能力映射）

- 出站（Transmit）
  - `create_transmit_sc(void *priv, struct transmit_sc *sc, unsigned int conf_offset)`
  - `delete_transmit_sc(void *priv, struct transmit_sc *sc)`
  - `create_transmit_sa(void *priv, struct transmit_sa *sa)`
  - `delete_transmit_sa(void *priv, struct transmit_sa *sa)`
  - `enable_transmit_sa(void *priv, struct transmit_sa *sa)` / `disable_transmit_sa(...)`
  - `get_transmit_next_pn(void *priv, struct transmit_sa *sa)` / `set_transmit_next_pn(...)`

- 入站（Receive）
  - `create_receive_sc(void *priv, struct receive_sc *sc, unsigned int conf_offset, int validation)`
  - `delete_receive_sc(void *priv, struct receive_sc *sc)`
  - `create_receive_sa(void *priv, struct receive_sa *sa)`
  - `delete_receive_sa(void *priv, struct receive_sa *sa)`
  - `enable_receive_sa(void *priv, struct receive_sa *sa)` / `disable_receive_sa(...)`
  - `get_receive_lowest_pn(void *priv, struct receive_sa *sa)` / `set_receive_lowest_pn(...)`

- EAPOL 收发
  - `.hapd_send_eapol` 或 `.send_eapol`；套接字初始化/读写可参考 `driver_macsec_linux.c` 与 `driver_macsec_qca.c`

调用顺序示意（简化）：
1) `macsec_init` → `set_offload` → `set_current_cipher_suite`
2) `create_transmit_sc` → `create_transmit_sa` → `enable_transmit_sa` → `enable_controlled_port(true)`
3) 对端上来：`create_receive_sc` → `create_receive_sa` → `enable_receive_sa`
4) 期间按需 `get/set PN`、`set_replay_protect`、CO 切换等；换钥时滚动 AN/SA
5) 退出/重建：`disable/delete` 对应 SA/SC → `macsec_deinit`

---

## 4. 我们的薄封装（driver_macsec_sdk.c）职责与要点

- 职责：
  - 在 `src/drivers` 新增 `driver_macsec_sdk.c`，实现上述回调；
  - 将回调参数序列化，经 Unix 域套接字发送给守护进程，等待应答并返回状态码；
  - 维护必要的本地上下文（接口名、是否启用 PAE 组播、可选 secy_id/映射缓存等）；
  - 初始化 PF_PACKET 原始套接字，收发 `ETH_P_PAE`（0x888e）。

- 关键要点：
  - EAPOL bypass：硬件必须配置 0x888e 上下行旁路，保证握手报文不被 MACsec 处理；参考 `driver_macsec_qca.c` 的 RX/TX 控制过滤配置思想。
  - SC/SA/AN 映射：AN 范围 0..3，通常硬件支持 1:4 SC→SA 映射；在守护进程侧维持 per-SC 的 AN→SA 索引表。
  - SCI 表示：SCI = 48-bit MAC + 16-bit Port，保持与 KAY 相同的字节序；Linux 参考实现通过 `mka_sci_u64()` 序列化。
  - PN 一致性：`get_transmit_next_pn`/`set_transmit_next_pn`、`get_receive_lowest_pn`/`set_receive_lowest_pn` 要保证大流量下原子性/线性一致（SDK 支持则直接用；否则守护进程加锁/栅栏）。
  - 受控端口：`enable_controlled_port` 应映射到数据面 gate/准入（有的硬件是 SecY enable/disable，或流量门控）。
  - 加密/完整性与 CO：`enable_encrypt` → TCI.E/TCI.C；`conf_offset` 支持 0/30/50 字节；与 KAY 配置保持一致。
  - 重放保护：`set_replay_protect(enabled, window)`；窗口大小与 KAY 相同；硬件若只支持固定窗口，需在 KAY 配置层约束。
  - 密钥/KeyID：`create_*_sa` 传入的 SAK 与 Key Identifier（从 `sa->pkey` 获取）原样传给 SDK；KeyID 长度可变，携带 length 字段；妥善管理 key slot。
  - 同步/幂等：所有回调用同步 IPC；守护进程需支持幂等（重复 `CREATE/DELETE/ENABLE/DISABLE` 安全），便于失败重试与重入。

---

## 5. IPC 协议设计（建议）

- 传输：AF_UNIX + SOCK_SEQPACKET（避免粘包），路径如 `/var/run/macsec-cp-agent.sock`；
- 鉴权：使用 `SO_PEERCRED` 校验 peer uid/pid；socket 文件属主 root、`0600`；必要时加 token；
- 时序：请求-应答，超时 200~500ms（按操作类型可调），失败重试 N 次（注意幂等）。

### 5.1 报文头（建议）

```
struct msg_hdr {
    char     magic[4];   // "MACS"
    uint8_t  version;    // 1
    uint8_t  op;         // enum macsec_op
    uint16_t reserved;   // 对齐/预留
    uint32_t seq;        // 请求序号
    int32_t  status;     // 守护进程->客户端：0=OK, 负值=错误
    uint32_t payload_len;// 紧随其后的 payload 长度
};
```

- 建议 `magic` 固定为 `"MACS"`，网络字节序统一使用小端（本地 AF_UNIX，不跨机）。

### 5.2 操作枚举（建议）

```
enum macsec_op {
    OP_PING = 0,

    OP_INIT,
    OP_DEINIT,
    OP_GET_CAP,
    OP_ENABLE_PROTECT,
    OP_ENABLE_ENCRYPT,
    OP_SET_REPLAY,
    OP_SET_CS,
    OP_ENABLE_PORT,
    OP_SET_OFFLOAD,

    OP_TX_SC_CREATE,
    OP_TX_SC_DELETE,
    OP_TX_SA_CREATE,
    OP_TX_SA_DELETE,
    OP_TX_SA_SET_ACTIVE,
    OP_TX_GET_PN,
    OP_TX_SET_PN,

    OP_RX_SC_CREATE,
    OP_RX_SC_DELETE,
    OP_RX_SA_CREATE,
    OP_RX_SA_DELETE,
    OP_RX_SA_SET_ACTIVE,
    OP_RX_GET_LOWEST_PN,
    OP_RX_SET_LOWEST_PN,

    OP_STATUS,
};
```

### 5.3 通用 TLV（可选）

- 为避免频繁变更结构，payload 建议采用简单 TLV：`type(16) + len(16) + value`，按需拼装：
  - `IFNAME`(str)、`SECY_ID`(u32)、`SCI`(u64 或 MAC(6)+PORT(2))、`AN`(u8)、`CO`(u8: 0/30/50)、`VALIDATION`(u8: 0/1/2)、`ENCRYPT`(u8)、`PROTECT`(u8)、`REPLAY_EN`(u8)、`REPLAY_WIN`(u32)、`CS`(u64)、`OFFLOAD`(u8)、`KEY`(bytes)、`KEY_LEN`(u16/32)、`KEYID`(bytes)+`KEYID_LEN`、`PN`(u32) 等。

### 5.4 每个操作的必要字段（示例）

- OP_INIT：`IFNAME`、`ALWAYS_INCLUDE_SCI`(u8)、`USE_ES`(u8)、`USE_SCB`(u8) → 返回 `SECY_ID`（如有）
- OP_ENABLE_PROTECT：`SECY_ID`、`PROTECT`
- OP_ENABLE_ENCRYPT：`SECY_ID`、`ENCRYPT`
- OP_SET_REPLAY：`SECY_ID`、`REPLAY_EN`、`REPLAY_WIN`
- OP_SET_CS：`SECY_ID`、`CS`
- OP_SET_OFFLOAD：`SECY_ID`、`OFFLOAD`
- OP_ENABLE_PORT：`SECY_ID`、`ENABLED`
- OP_TX_SC_CREATE：`SECY_ID`、`SCI`、`CO`
- OP_TX_SA_CREATE：`SECY_ID`、`SCI`、`AN`、`KEY`、`KEY_LEN`、`KEYID`(+`LEN`)、`CONFIDENTIALITY`(可由 ENCRYPT/CO 推导) 、`NEXT_PN`
- OP_TX_SA_SET_ACTIVE：`SECY_ID`、`SCI`、`AN`、`ACTIVE`
- OP_TX_GET_PN / OP_TX_SET_PN：`SECY_ID`、`SCI`、`AN`、`PN`
- OP_RX_SC_CREATE：`SECY_ID`、`SCI`、`CO`、`VALIDATION`
- OP_RX_SA_CREATE：`SECY_ID`、`SCI`、`AN`、`KEY`、`KEY_LEN`、`KEYID`(+`LEN`)、`ENABLE_RECEIVE`、`NEXT_PN`
- OP_RX_SA_SET_ACTIVE：`SECY_ID`、`SCI`、`AN`、`ACTIVE`
- OP_RX_GET_LOWEST_PN / OP_RX_SET_LOWEST_PN：`SECY_ID`、`SCI`、`AN`、`PN`

### 5.5 错误码/超时/幂等

- `status`：0 成功，`-EEXIST/-ENOENT/-EINVAL/-EAGAIN/-ETIMEDOUT/-ENOTSUP` 等；
- 幂等：重复 `CREATE` 若对象已存在返回 0 或 `-EEXIST` 但对端视作成功；重复 `DELETE` 若不存在视作成功；
- 超时：客户端 200~500ms；`PN`/`ENABLE/DISABLE` 之类可收紧到 100~200ms；
- 并发：
  - 同一 `SCI/AN` 的 `ENABLE/DISABLE`/`SET_PN` 需串行；
  - `CREATE` 与 `DELETE` 避免交叉（守护进程侧做对象锁）。

### 5.6 安全/健壮性

- `SO_PEERCRED` 校验、最小权限；
- 输入长度/边界检查；
- 速率限制、异常断连自恢复（客户端可重连/重发 `PING` 校验服务端存活）。

---

## 6. 守护进程（OS 机制）实现要点

- lcmgr/SDK 调用：抽象成 SecY/SC/SA API，严格按 op 执行，返回明确错误码；
- EAPOL bypass：配置 `0x888e` 上下行旁路（RX/TX 控制路径），确保握手包不经 MACsec 数据面处理；
- SCI 表示：推荐使用 64-bit SCI（MAC<<16 | Port），避免结构体填充与字节序分歧；
- PN 读写：
  - TX `next_pn` 与 RX `lowest_pn` 操作需具备原子性；
  - 高速转发时 `get PN` 可能开销较大，必要时驱动/SDK 提供快照式读取；
- SA 滚动：
  - 新旧 SA 并存期（old active, new prepare）；MKA 将发起 `enable new AN` → 关闭旧 AN；
  - 删旧 SA 需确认不再被引用；
- 资源生命周期：对象缓存（`SECY_ID, SCI, AN` → handle）；重复 `CREATE` 返回已存在（幂等）；
- 日志/度量：记录每次配置、失败原因、时延、PN 状态；
- 升级与恢复：守护进程重启后可根据 `SECY_ID/SCI` 进行重建或与硬件状态对齐；客户端可在 `INIT` 中协商能力。

---

## 7. 构建与集成步骤

1) 新增文件：`src/drivers/driver_macsec_sdk.c`
2) 注册驱动：修改 `src/drivers/drivers.c`
   ```c
   #ifdef CONFIG_DRIVER_MACSEC_SDK
       &wpa_driver_macsec_sdk_ops,
   #endif
   ```
3) Makefile：在 wpa_supplicant/hostapd 对应 Makefile 增加对象编译（与 `driver_macsec_linux.o` 类似）：
   - `.config`/编译选项：
     - `CONFIG_MACSEC=y`
     - `CONFIG_DRIVER_MACSEC_SDK=y`
   - 若有公共头/库依赖（无网络依赖，IPC 与 PF_PACKET 为系统接口），通常无需新增外部库。
4) 运行参数：
   - `wpa_supplicant -D macsec_sdk -i <ifname> -c <conf>`
   - 配置文件参考：`wpa_supplicant/wpa_supplicant.conf` 中的
     - MACsec + EAP 示例（`macsec_policy=1`）
     - 或预共享密钥（`mka_cak/mka_ckn`）示例

---

## 8. 代码骨架（驱动侧，伪代码）

```c
// src/drivers/driver_macsec_sdk.c（片段示意）

struct macsec_sdk_drv {
    struct driver_wired_common_data common;
    int ctrl_fd;                // AF_UNIX 控制通道
    char sock_path[108];
    int use_pae_group_addr;
    uint32_t secy_id;          // 可选：由守护进程分配
};

static int sdk_ipc_req(struct macsec_sdk_drv *drv,
                       const void *req, size_t rlen,
                       void *resp, size_t rmax, int timeout_ms)
{
    // 发送请求；poll + recv 带超时；解析 msg_hdr 与 payload；
    return 0; // 0=OK, 其他=错误
}

static void * macsec_sdk_wpa_init(void *ctx, const char *ifname)
{
    struct macsec_sdk_drv *drv = os_zalloc(sizeof(*drv));
    if (!drv) return NULL;
    if (driver_wired_init_common(&drv->common, ifname, ctx) < 0) {
        os_free(drv); return NULL;
    }
    // drv->ctrl_fd = socket(AF_UNIX, SOCK_SEQPACKET, 0); connect(...)
    return drv;
}

static void macsec_sdk_wpa_deinit(void *priv)
{
    struct macsec_sdk_drv *drv = priv;
    driver_wired_deinit_common(&drv->common);
    if (drv->ctrl_fd >= 0) close(drv->ctrl_fd);
    os_free(drv);
}

static int macsec_sdk_macsec_init(void *priv, struct macsec_init_params *p)
{
    struct macsec_sdk_drv *drv = priv;
    // 发送 OP_INIT：IFNAME + always_include_sci/use_es/use_scb
    // 返回 secy_id（可选）
    return 0;
}

static int macsec_sdk_enable_encrypt(void *priv, bool en)
{
    struct macsec_sdk_drv *drv = priv;
    // 发送 OP_ENABLE_ENCRYPT(en)
    return 0;
}

// 其余回调：create/delete SC/SA、enable/disable、get/set PN、set_replay、set_cs、set_offload、enable_port ...

const struct wpa_driver_ops wpa_driver_macsec_sdk_ops = {
    .name = "macsec_sdk",
    .desc = "MACsec driver via SDK/IPC",
    .get_ssid = driver_wired_get_ssid,
    .get_bssid = driver_wired_get_bssid,
    .get_capa = driver_wired_get_capa,
    .init = macsec_sdk_wpa_init,
    .deinit = macsec_sdk_wpa_deinit,
    .hapd_send_eapol = /* 参考 driver_macsec_linux.c */,

    .macsec_init = macsec_sdk_macsec_init,
    .macsec_deinit = /* ... */,
    .macsec_get_capability = /* 返回 MACSEC_CAP_INTEG_AND_CONF */,
    .enable_protect_frames = /* ... */,
    .enable_encrypt = macsec_sdk_enable_encrypt,
    .set_replay_protect = /* ... */,
    .set_current_cipher_suite = /* ... */,
    .enable_controlled_port = /* ... */,
    .get_receive_lowest_pn = /* ... */,
    .set_receive_lowest_pn = /* ... */,
    .get_transmit_next_pn = /* ... */,
    .set_transmit_next_pn = /* ... */,
    .create_receive_sc = /* ... */,
    .delete_receive_sc = /* ... */,
    .create_receive_sa = /* ... */,
    .delete_receive_sa = /* ... */,
    .enable_receive_sa = /* ... */,
    .disable_receive_sa = /* ... */,
    .create_transmit_sc = /* ... */,
    .delete_transmit_sc = /* ... */,
    .create_transmit_sa = /* ... */,
    .delete_transmit_sa = /* ... */,
    .enable_transmit_sa = /* ... */,
    .disable_transmit_sa = /* ... */,
};
```

---

## 9. 运行与配置

- 启动示例：
  - `wpa_supplicant -D macsec_sdk -i eth0 -c /etc/wpa_supplicant.conf`
- 配置文件（参考现有样例 `wpa_supplicant/wpa_supplicant.conf`）：
  - EAP：
    ```
    network={
        key_mgmt=IEEE8021X
        eap=TTLS
        phase2="auth=PAP"
        identity="user@example.com"
        password="secret"
        ca_cert="/etc/cert/ca.pem"
        eapol_flags=0
        macsec_policy=1
    }
    ```
  - 预共享模式（MKA PSK）：
    ```
    network={
        key_mgmt=NONE
        eapol_flags=0
        macsec_policy=1
        mka_cak=0123456789ABCDEF0123456789ABCDEF
        mka_ckn=6162636465666768696A6B6C6D6E6F707172737475767778797A303132333435
        mka_priority=128
    }
    ```
- 受控端口/策略：`macsec_policy=1` 表示启用；可结合 `macsec_offload`（0/1/2）。

---

## 10. 测试计划

- 基础连通：
  - 守护进程存活、IPC 连通（OP_PING）；
  - `macsec_init` 成功、SecY 创建；EAPOL bypass 生效；MKA 能完成；能 ping 通；
- 功能覆盖：
  - `enable_protect_frames`/`enable_encrypt` 切换（完整性-only vs 加密）；
  - `set_replay_protect` 窗口大小生效；
  - CO 0/30/50 切换；cipher suite（GCM-128/256）切换；
- PN 行为：
  - `get_transmit_next_pn`/`set_transmit_next_pn`/`get_receive_lowest_pn`/`set_receive_lowest_pn` 在大流量下正确且无回卷；
  - 重启/重连后的 PN 持久化策略（避免重放风险）；
- 生命周期：
  - SA 滚动（新 AN 启用、旧 AN 停用与删除）；SC/SA 删除无泄露；
- 异常与恢复：
  - IPC 断开/重连自恢复；幂等处理；
  - SDK/lcmgr 返回错误时的回滚与重试；
- 性能：
  - 线速转发下控制面操作时延；PN 读取开销；
- 规模/多实例：
  - 多端口、多邻居、多 SC/SA 并行配置的稳定性。

---

## CTC SDK 适配映射（速查）

本节给出 wpa_supplicant 驱动回调到 CTC SDK 的直接映射与关键字段对应关系，源自 docs/ctc-macsec-doc.md 的实践片段，便于实现守护进程侧的 lcmgr/SDK 封装。

- 核心对象与类型
  - SC 对象：`ctc_dot1ae_sc_t`；RX/INGRESS 用 `sc.dir = CTC_DOT1AE_SC_DIR_RX`，TX/EGRESS 用 `CTC_DOT1AE_SC_DIR_TX`
  - SA 对象：`ctc_dot1ae_sa_t`；通过 `sc.ext_data = &sa; sc.property = CTC_DOT1AE_SC_PROP_SA_CFG` 更新
  - 通道 ID：`sc.chan_id = <u32>`；端口方向属性绑定 `CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID`
  - AN 使能位图：`CTC_DOT1AE_SC_PROP_AN_EN`（`data` 为位图）
  - SCI 设置：`CTC_DOT1AE_SC_PROP_SCI`（`ext_data` 指向 8 字节 SCI）
  - 重放保护：`CTC_DOT1AE_SC_PROP_REPLAY_PROTECT_EN`、`CTC_DOT1AE_SC_PROP_REPLAY_WINDOW_SIZE`
  - 端口开关：`CTC_PORT_DIR_PROP_DOT1AE_EN`（按方向）
  - WAN/Clear-Tag：创建 SC 时 `sc.clear_tag_en = 1`；分流时在 SCL/ACL `DOT1AE_CHAN_ID` 动作中附加 clear-tag 模式（单/双 VLAN）

- 驱动回调 → SDK 操作（典型映射）
  - `.create_receive_sc(ifname, sci, conf_offset, validation)`：
    - `ctcs_dot1ae_add_sec_chan()` 创建 RX SC；
    - `CTC_DOT1AE_SC_PROP_SCI` 设置 SCI；
    - `CTC_DOT1AE_SC_PROP_REPLAY_*` 依据 `.set_replay_protect()` 配置；
    - 端口侧：`CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID` 绑定到入口端口；
  - `.create_receive_sa(sci, an, key, pn, enable)`：
    - `CTC_DOT1AE_SC_PROP_SA_CFG`，在 `sa` 中：`sa.an = an`；`CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_KEY)` 与 `sa.key[...]`；必要时设置 `sa.icv_error_action`；
    - `CTC_DOT1AE_SC_PROP_AN_EN` 打开对应 AN bit；
  - `.enable_receive_sa / .disable_receive_sa`：
    - 更新 `CTC_DOT1AE_SC_PROP_AN_EN` 位图（置/清该 AN）；
  - `.set_receive_lowest_pn`：
    - 若 SDK 提供 RX PN 接口，设置 SA 的最低 PN；没有现成示例时可在 `SA_CFG` 中使用相应 flag（与 TX `NEXT_PN` 类似）；
  - `.create_transmit_sc(sci, conf_offset)`：
    - `ctcs_dot1ae_add_sec_chan()` 创建 TX SC；
    - `CTC_DOT1AE_SC_PROP_SCI` 设置 SCI；
    - 若 `always_include_sci`：`CTC_DOT1AE_SC_PROP_INCLUDE_SCI = 1`；
  - `.create_transmit_sa(an, key, next_pn, encrypt/conf_offset)`：
    - `CTC_DOT1AE_SC_PROP_SA_CFG`，在 `sa` 中：`sa.an = an`；
      - `CTC_DOT1AE_SA_FLAG_KEY` + `sa.key[...]`
      - `CTC_DOT1AE_SA_FLAG_NEXT_PN` + `sa.next_pn = next_pn`
      - 若加密：`CTC_DOT1AE_SA_FLAG_ENCRYPTION` + `sa.confid_offset = {0,30,50}`
    - 使能 AN：`CTC_DOT1AE_SC_PROP_AN_EN` 相应位
  - `.get_transmit_next_pn / .set_transmit_next_pn`：
    - 调用对应 PN get/set 接口或通过 `SA_CFG` 更新 `NEXT_PN`；
  - `.enable_controlled_port(enabled)`：
    - 按方向调用 `ctcs_port_set_direction_property(..., CTC_PORT_DIR_PROP_DOT1AE_EN, ...)`；RX/INGRESS 为入站解密，TX/EGRESS 为出站加密

实现提示：SC/SA 创建后再做属性更新；AN 打开前需确保密钥/PN 就绪；幂等支持重复下发不会破坏状态。

---

## 常见模式配置样例（CTC）

以下片段均可作为守护进程侧对 SDK 的具体调用模板，需将接口参数与 wpa_supplicant 回调中的 `SCI/AN/KEY/PN/CO` 等对齐。

### P2P 入站解密（单邻居）

```c
/* 1) 创建 RX SC（chan_id=2） */
ctc_dot1ae_sc_t sc; sal_memset(&sc, 0, sizeof(sc));
sc.dir = CTC_DOT1AE_SC_DIR_RX; sc.chan_id = 2;
ctcs_dot1ae_add_sec_chan(lchip, &sc);

/* 2) 设置 SCI */
ctc_dot1ae_sc_t sec_chan; uint8 sci[8] = { /* 填入 8 字节 SCI */ };
sal_memset(&sec_chan, 0, sizeof(sec_chan));
sec_chan.chan_id = 2; sec_chan.ext_data = sci;
sec_chan.property = CTC_DOT1AE_SC_PROP_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/* 3) 配置 SA（AN=1、ICV 处理）并写入密钥 */
ctc_dot1ae_sa_t sa; sal_memset(&sa, 0, sizeof(sa));
sal_memset(&sc, 0, sizeof(sc)); sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG; sc.chan_id = 2;
sa.an = 1; sa.icv_error_action = CTC_EXCP_FWD_AND_TO_CPU; /* 示例：ICV 错包转发+上送 */
CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_KEY);
/* sa.key[...] 填入 128/256-bit 密钥 */
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/* 4) 使能 AN=1 */
sal_memset(&sec_chan, 0, sizeof(sec_chan));
sec_chan.chan_id = 2; sec_chan.data = (1u << 1); /* bitmap: AN1 */
sec_chan.property = CTC_DOT1AE_SC_PROP_AN_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/* 5) 配置重放保护（可选） */
sal_memset(&sec_chan, 0, sizeof(sec_chan));
sec_chan.chan_id = 2; sec_chan.data = 1; /* enable */
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_PROTECT_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);
sal_memset(&sec_chan, 0, sizeof(sec_chan));
sec_chan.chan_id = 2; sec_chan.data = 100; /* window */
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_WINDOW_SIZE;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/* 6) 端口绑定与启用（入口） */
uint32 gport = <port>; /* 物理端口 */
ctcs_port_set_direction_property(lchip, gport,
    CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID, CTC_INGRESS, 2);
ctcs_port_set_direction_property(lchip, gport,
    CTC_PORT_DIR_PROP_DOT1AE_EN, CTC_INGRESS, 1);
```

### P2MP 入站解密（多邻居）

关键区别：创建多个 RX SC，均 `sc.is_p2mp = 1`，并在同一入口端口绑定多个 `chan_id` 后统一启用。

```c
/* 创建 chan_id=2,3，均 is_p2mp=1；分别配置各自 SCI/SA/AN/重放窗口（同上） */
/* 端口绑定两个通道并使能 */
ctcs_port_set_direction_property(lchip, gport,
    CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID, CTC_INGRESS, 2);
ctcs_port_set_direction_property(lchip, gport,
    CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID, CTC_INGRESS, 3);
ctcs_port_set_direction_property(lchip, gport,
    CTC_PORT_DIR_PROP_DOT1AE_EN, CTC_INGRESS, 1);
```

驱动侧建议：当 KAY 有多个 peer 的 RX SC 时，将其映射为多个 `chan_id` 并在端口方向重复绑定。

### WAN MACsec（Clear-Tag，按 VLAN 渠道分流）

- 创建 RX SC 时：`sc.clear_tag_en = 1` 进入 WAN 模式（加密/解密跳过 VLAN tag）；
- 根据业务需要，使用 SCL（入站）/ACL（出站）匹配条件，并通过 `DOT1AE_CHAN_ID` 动作为不同流选择 `chan_id` 和 clear-tag 行为：

```c
/* SCL: 入站选择 chan_id=2，并指定仅跳过单 VLAN */
ctc_scl_field_action_t act; sal_memset(&act, 0, sizeof(act));
act.type = CTC_SCL_FIELD_ACTION_TYPE_DOT1AE_CHAN_ID;
act.data0 = 2; /* chan_id */
act.data1 = CTC_DOT1AE_CLEAR_TAG_SINGLE; /* 或 DOUBLE */
act.ext_data = &act.data1;
ctcs_scl_add_action_field(lchip, entry_id, &act);

/* ACL: 出站（加密侧）同理，使用 CTC_ACL_FIELD_ACTION_DOT1AE_CHAN_ID */
```

匹配字段示例：按 `MAC_SA`、VLAN 等。示例中通过 `MAC_SA` 最低字节区分两类流，分别选择单/双 VLAN 跳过。

### CloudSec（隧道叠加场景）

- 入站（解密后再做 VXLAN 终结/映射）：在 overlay tunnel 参数中绑定 `dot1ae_chan_id`：

```c
ctc_overlay_tunnel_param_t p; sal_memset(&p, 0, sizeof(p));
p.type = CTC_OVERLAY_TUNNEL_TYPE_VXLAN;
p.src_vn_id = 100; p.ipda.ipv4 = 0x01010101; p.ipsa.ipv4 = 0x02020202;
p.action.dst_vn_id = 1000; p.dot1ae_chan_id = 2; /* 绑定 RX chan */
ctcs_overlay_tunnel_add_tunnel(lchip, &p);
```

- 出站（加密绑定至隧道 NH）：

```c
ctc_ip_tunnel_nh_param_t nh; sal_memset(&nh, 0, sizeof(nh));
nh.dsnh_offset = 10; nh.oif.gport = 0x0002; nh.oif.oif_type = CTC_NH_OIF_TYPE_ROUTED_PORT;
nh.tunnel_info.tunnel_type = CTC_TUNNEL_TYPE_VXLAN_IN4;
nh.tunnel_info.ip_sa.ipv4 = 0x01010101; nh.tunnel_info.ip_da.ipv4 = 0x02020202;
nh.tunnel_info.flag |= CTC_IP_NH_TUNNEL_FLAG_MAP_TTL | CTC_IP_NH_TUNNEL_FLAG_STRIP_VLAN;
nh.tunnel_info.dot1ae_chan_id = 1; /* 绑定 TX chan */
ctcs_nh_add_ip_tunnel(lchip, 10, &nh);
```

### 出站加密（P2P）

```c
/* 1) 创建 TX SC（chan_id=1）并设置 SCI/Include-SCI */
ctc_dot1ae_sc_t sc, sec_chan; sal_memset(&sc, 0, sizeof(sc));
sc.dir = CTC_DOT1AE_SC_DIR_TX; sc.chan_id = 1; ctcs_dot1ae_add_sec_chan(lchip, &sc);
uint8 sci[8] = { /* ... */ }; sal_memset(&sec_chan, 0, sizeof(sec_chan));
sec_chan.chan_id = 1; sec_chan.ext_data = sci; sec_chan.property = CTC_DOT1AE_SC_PROP_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);
sal_memset(&sec_chan, 0, sizeof(sec_chan));
sec_chan.chan_id = 1; sec_chan.data = 1; sec_chan.property = CTC_DOT1AE_SC_PROP_INCLUDE_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/* 2) 配置 SA（AN=1、密钥、NEXT_PN、加密与机密性偏移）并使能 AN */
ctc_dot1ae_sa_t sa; sal_memset(&sa, 0, sizeof(sa));
sal_memset(&sc, 0, sizeof(sc)); sc.ext_data = &sa; sc.property = CTC_DOT1AE_SC_PROP_SA_CFG; sc.chan_id = 1;
sa.an = 1; CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_NEXT_PN); sa.next_pn = 2;
CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_KEY); /* sa.key[...] = ... */
CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_ENCRYPTION); sa.confid_offset = 0; /* 0/30/50 */
ctcs_dot1ae_update_sec_chan(lchip, &sc);
sal_memset(&sec_chan, 0, sizeof(sec_chan));
sec_chan.chan_id = 1; sec_chan.data = (1u << 1); sec_chan.property = CTC_DOT1AE_SC_PROP_AN_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/* 3) 端口侧：出站绑定与启用 */
ctcs_port_set_direction_property(lchip, gport,
    CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID, CTC_EGRESS, 1);
ctcs_port_set_direction_property(lchip, gport,
    CTC_PORT_DIR_PROP_DOT1AE_EN, CTC_EGRESS, 1);
```

### 统计对接

- 基于 channel（P2P 常用）：

```c
ctc_dot1ae_stats_t st; sal_memset(&st, 0, sizeof(st));
ctcs_dot1ae_get_stats(lchip, /*chan_id*/2, &st);
```

- 基于 port（P2MP 常用）：

```c
ctc_dot1ae_an_stats_t pst; sal_memset(&pst, 0, sizeof(pst));
ctcs_port_get_direction_property(lchip, gport,
    CTC_PORT_DIR_PROP_DOT1AE_STATICS, CTC_INGRESS, (void*)&pst);
```

---

## 关键实现注意事项（与 KAY 语义对齐）

- SCI 编码
  - KAY 侧 SCI 一般为 8 字节（MAC(6) + Port(2)）；SDK 亦按 8 字节传入；请保持字节序一致（通常高字节在前）。
- Validation/ICV 策略
  - KAY 的 `validation` 级别需映射到 SDK 的 ICV 错误处理：`sa.icv_error_action` 可配置为丢弃、转发并上送 CPU 等；
  - 建议按策略区分：生产建议默认丢弃；调试阶段可 `FWD_AND_TO_CPU`。
- 重放保护
  - 由 `.set_replay_protect(enabled, window)` 驱动回调触发，映射到 `CTC_DOT1AE_SC_PROP_REPLAY_*`；
  - 窗口在 RX SC 维度生效；
- AN 使能与滚动
  - 对应 `CTC_DOT1AE_SC_PROP_AN_EN` 位图；MKA 切换新 AN 时先打开新 AN，再关闭旧 AN，最后删除旧 SA；
- PN 管理
  - TX 使用 `CTC_DOT1AE_SA_FLAG_NEXT_PN` 设置；RX 最低 PN 需结合 SDK 能力实现；
  - PN 读写需具备原子性；高负载时避免频繁读取；
- 端口绑定与多 chan
  - P2MP 场景可在同一入口端口重复绑定多个 `chan_id`；
  - 出站/入站方向需分别设置 `CHAN_ID` 与 `EN`。
- WAN/Clear-Tag
  - `sc.clear_tag_en = 1` 打开 WAN 模式；SCL/ACL 的 `DOT1AE_CHAN_ID` 动作可进一步指定跳过单/双 VLAN；
- EAPOL bypass
  - 仍需独立配置旁路（不在上述示例中体现），确保 `ETH_P_PAE` 报文不上 MACsec 数据面；

---

## 最小可用子集（建议迭代顺序）

1) P2P 基本可用（单邻居）
   - RX：`create_receive_sc/sa` + `AN_EN` + `REPLAY_*` + 端口 `CHAN_ID/EN`
   - TX：`create_transmit_sc/sa` + `INCLUDE_SCI` + `NEXT_PN` + `AN_EN` + 端口 `CHAN_ID/EN`
2) PN 读写与 SA 滚动
   - `get/set_transmit_next_pn`、`get/set_receive_lowest_pn`；滚动流程幂等
3) P2MP / WAN（Clear-Tag）
   - 多 SC 绑定、SCL/ACL 分流、单/双 VLAN 跳过
4) CloudSec 叠加
   - 隧道/NH 与 `dot1ae_chan_id` 绑定


---

## 11. 兼容性与注意事项

- 不依赖 Linux 内核 macsec 模块；本方案完全由 SDK 驱动数据面；
- 若平台同时存在内核 macsec，请确保不加载或不使用 `-D macsec_linux`，避免冲突；
- 多链路/多端口情况下，`SECY_ID`/`SCI` 命名与隔离策略需明确；
- `set_offload` 的语义需与硬件能力对齐（不可用则返回 `-ENOTSUP` 并在上层禁用 offload）；
- EAPOL bypass 为握手关键，务必确认 RX/TX 路径都绕过 MACsec；
- 严格校验所有 IPC payload 长度与边界，避免崩溃与提权风险。

---

## 12. 开发清单（Checklist）

- [ ] 定义 IPC 协议（头/枚举/TLV），约定 socket 路径与权限
- [ ] 在 `src/drivers` 新增 `driver_macsec_sdk.c`，完成最小回调集
- [ ] 在 `src/drivers/drivers.c` 注册 `wpa_driver_macsec_sdk_ops`
- [ ] Makefile/.config：启用 `CONFIG_MACSEC=y` 与 `CONFIG_DRIVER_MACSEC_SDK=y`
- [ ] 守护进程实现各 OP → lcmgr/SDK 调用路径（含 EAPOL bypass 配置）
- [ ] 完善日志、错误码、幂等、重连
- [ ] 端到端联调（EAP/PSK），通过基础/功能/PN/生命周期测试
- [ ] 压测与稳定性验证，修复竞态

---

## 13. 风险与缓解

- PN 竞态/回卷 → 原子操作+互斥；上线前做压力与异常场景验证
- EAPOL 未正确 bypass → 明确下发控制过滤规则；连通自检（握手失败报警）
- IPC 超时/丢包/重连 → 有限次重试 + 幂等操作；守护进程健康检查
- 能力不匹配（CO/窗口/cipher）→ 在 `INIT/GET_CAP` 协商或在上层禁用不支持项
- 重启/升级 → 守护进程与硬件状态对齐/重建；客户端自恢复

---

## 14. 参考源码位置（本仓库）

- 驱动回调定义：`src/drivers/driver.h`
- Linux 内核 MACsec 适配：`src/drivers/driver_macsec_linux.c`
- QCA offload 示例：`src/drivers/driver_macsec_qca.c`
- KAY/MKA 结构与 API：`src/pae/ieee802_1x_kay.h`
- 示例配置：`wpa_supplicant/wpa_supplicant.conf`

---

## 15. 结论

- 在 `src/drivers` 新增薄封装 + AF_UNIX IPC，由现有 OS 机制调用 ASIC SDK/lcmgr，是复用 wpa_supplicant 控制面的最小代价方案；
- 关键在于：EAPOL bypass、AN/PN 一致性、幂等/错误处理、IPC 安全与时序；
- 参照 `driver_macsec_linux.c`/`driver_macsec_qca.c` 的时序与参数，可以快速落地并可靠运行。
