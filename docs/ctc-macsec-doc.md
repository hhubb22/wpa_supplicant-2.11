# SDK API使用

## 解密配置

### P2P解密配置

P2P是指一个设备对应一个设备，只对来自一个设备的加密报文进行解密

```c
/*1. 创建解密sec-chan*/
ctc_dot1ae_sc_t  sc;
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));

sc.dir = CTC_DOT1AE_SC_DIR_RX;
sc.chan_id = 2; /*sec chan id*/
ctcs_dot1ae_add_sec_chan(lchip, &sc);

/*2. 更新解密chan sci*/
ctc_dot1ae_sc_t sec_chan;
uint8 sci_tmp[8] = {0};

sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));

sec_chan.chan_id = 2; /*sec chan id*/
sci_tmp[0] = 0x30;
sci_tmp[1] = 0x31;
sci_tmp[2] = 0x32;
sci_tmp[3] = 0x33;
sci_tmp[4] = 0x34;
sec_chan.ext_data = &sci_tmp[0];
sec_chan.property = CTC_DOT1AE_SC_PROP_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*3. 更新解密chan sa-cfg an 1 action*/
ctc_dot1ae_sc_t sc;
ctc_dot1ae_sa_t sa;
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;
```

```c
sc.chan_id = 2; /*sec chan id*/
sa.an = 1;
sa.icv_error_action = CTC_EXCP_FWD_AND_TO_CPU;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*4. 更新解密chan an bitmap*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));

sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 2;
sec_chan.property = CTC_DOT1AE_SC_PROP_AN_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*5. 更新解密chan 1 aes-key*/
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 2; /*sec chan id*/
sa.an = 1;
CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_KEY);
sa.key[0] = 0x31; /*设置aes-key*/
sa.key[1] = 0x32;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*6. 更新解密chan 重放保护*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 1;
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_PROTECT_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 100;
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_WINDOW_SIZE;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*7. 端口上配置MACsec解密chan*/
uint32 gport = 0;
uint32 prop = 0;
ctc_direction_t dir = 0;
uint32 value = 0;

gport = 1;  /*端口id*/
prop  = CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID;
dir   = CTC_INGRESS; /*入口方向*/
value = 2; /*sec chan id*/
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);

/*8. 端口上使能MACsec*/
gport = 1;  /*端口id*/
prop  = CTC_PORT_DIR_PROP_DOT1AE_EN;
dir   = CTC_INGRESS; /*入口方向*/
value = 1; /*sec chan id*/
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);
```

## P2MP解密配置

P2MP是指一个设备连接多个设备，可以同时对来自多个设备的加密报文进行解密

```c
/*1. 创建解密sec-chan 2*/
ctc_dot1ae_sc_t  sc;
sal_memset(&sc,0,sizeof(ctc_dot1ae_sc_t));
sc.dir =  CTC_DOT1AE_SC_DIR_RX;
sc.chan_id = 2; /*sec chan id*/
sc.is_p2mp = 1; /*enable p2mp mode*/
ctcs_dot1ae_add_sec_chan(lchip, &sc);

/*2. 更新解密chan 2 sci*/
ctc_dot1ae_sc_t sec_chan;
uint8 sci_tmp[8] = {0};
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sci_tmp[0] = 0x30;
sci_tmp[1] = 0x31;
sci_tmp[2] = 0x32;
sci_tmp[3] = 0x33;
sci_tmp[4] = 0x34;
sec_chan.ext_data = &sci_tmp[0];
sec_chan.property = CTC_DOT1AE_SC_PROP_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*3. 创建解密sec-chan 3*/
sal_memset(&sc,0,sizeof(ctc_dot1ae_sc_t));
sc.dir =  CTC_DOT1AE_SC_DIR_RX;
sc.chan_id = 3; /*sec chan id*/
sc.is_p2mp = 1; /*enable p2mp mode*/
ctcs_dot1ae_add_sec_chan(lchip, &sc);

/*4. 更新解密chan 3 sci*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 3; /*sec chan id*/
sci_tmp[0] = 0x10;
sci_tmp[1] = 0x11;
sci_tmp[2] = 0x12;
sci_tmp[3] = 0x13;
sci_tmp[4] = 0x14;
sec_chan.ext_data = &sci_tmp[0];
sec_chan.property = CTC_DOT1AE_SC_PROP_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*5. 更新解密chan 2 sa-cfg an 1 action*/
ctc_dot1ae_sc_t sc;
ctc_dot1ae_sa_t sa;
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 2; /*sec chan id*/
sa.an = 1;
sa.icv_error_action = CTC_EXCP_FWD_AND_TO_CPU;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*6. 更新解密chan 2 an bitmap*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));

sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 2;
sec_chan.property = CTC_DOT1AE_SC_PROP_AN_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*7. 更新解密chan 1 aes-key*/
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 2; /*sec chan id*/
sa.an = 1;
CTC_SET_FLAG(sa.upd_flag,CTC_DOT1AE_SA_FLAG_KEY);
sa.key[0]=0x31; /*设置aes-key*/
sa.key[1]=0x32;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*8. 更新解密chan 重传保护*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 1;
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_PROTECT_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 100;
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_WINDOW_SIZE;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*9. 更新解密chan 3 sa-cfg an 1 action*/
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;
sc.chan_id = 3; /*sec chan id*/
sa.an = 1;
sa.icv_error_action = CTC_EXCP_FWD_AND_TO_CPU;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*10. 更新解密chan 3 an bitmap*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 3; /*sec chan id*/
sec_chan.data = 2;
sec_chan.property = CTC_DOT1AE_SC_PROP_AN_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*11. 更新解密chan 1 aes-key*/
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 3; /*sec chan id*/
sa.an = 1;
CTC_SET_FLAG(sa.upd_flag,CTC_DOT1AE_SA_FLAG_KEY);
sa.key[0]=0x21; /*设置aes-key*/
sa.key[1]=0x22;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*12. 更新解密chan 重传保护*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 3; /*sec chan id*/
sec_chan.data = 1;
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_PROTECT_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 3; /*sec chan id*/
sec_chan.data = 100;
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_WINDOW_SIZE;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*13. 端口上配置MACsec解密chan 2和3*/
uint32 gport =0;
uint32 prop = 0;
ctc_direction_t dir = 0;
uint32 value = 0;

gport = 1; /*端口id*/
prop = CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID;
dir = CTC_INGRESS; /*入口方向*/
value = 2;
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);

gport = 1; /*端口id*/
prop = CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID;
dir = CTC_INGRESS; /*入口方向*/
value = 3;
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);

/*14. 端口上使能MACSec*/
gport = 1; /*端口id*/
prop = CTC_PORT_DIR_PROP_DOT1AE_EN;
dir = CTC_INGRESS; /*入口方向*/
value = 1; /*sec chan id*/
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);
```

## WAN MACsec 解密配置

WAN MACsec 是指不对报文的二层和vlan转发数据进行加密，可以跳过vlan tag加密，加密报文在网络中还是可以基于vlan进行转发，解密的时候也可以跳过vlan tag进行报文数据解密

```c
/*1. 创建解密sec-chan 2*/
ctc_dot1ae_sc_t  sc;
sal_memset(&sc,0,sizeof(ctc_dot1ae_sc_t));
sc.dir =  CTC_DOT1AE_SC_DIR_RX;
sc.chan_id = 2; /*sec chan id*/
sc.clear_tag_en = 1; /*enable WAN MACsec mode*/
ctcs_dot1ae_add_sec_chan(lchip, &sc);

/*2. 更新解密chan 2 sci*/
ctc_dot1ae_sc_t sec_chan;
uint8 sci_tmp[8] = {0};
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sci_tmp[0] = 0x30;
sci_tmp[1] = 0x31;
sci_tmp[2] = 0x32;
sci_tmp[3] = 0x33;
sci_tmp[4] = 0x34;
sec_chan.ext_data = &sci_tmp[0];
sec_chan.property = CTC_DOT1AE_SC_PROP_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*4. 更新解密chan 2 sa-cfg an 1 action*/
ctc_dot1ae_sc_t sc;
ctc_dot1ae_sa_t sa;
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 2; /*sec chan id*/
sa.an = 1;
sa.icv_error_action = CTC_EXCP_FWD_AND_TO_CPU;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*5. 更新解密chan 2 an bitmap*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));

sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 2;
sec_chan.property = CTC_DOT1AE_SC_PROP_AN_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*6. 更新解密chan an 1 aes-key*/
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 2; /*sec chan id*/
sa.an = 1;
CTC_SET_FLAG(sa.upd_flag,CTC_DOT1AE_SA_FLAG_KEY);
sa.key[0]=0x31; /*设置aes-key*/
sa.key[1]=0x32;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*7. 更新解密chan 重传保护*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 1;
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_PROTECT_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 100;
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_WINDOW_SIZE;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*8. 端口上配置MACsec解密Chan 2和3*/
uint32 gport =0;
uint32 prop = 0;
ctc_direction_t dir = 0;
uint32 value = 0;

gport = 1; /*端口id*/
prop = CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID;
dir = CTC_INGRESS; /*入口方向*/
value = 2;
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);

/*14. 端口上使能MACsec*/
gport = 1; /*端口id*/
prop = CTC_PORT_DIR_PROP_DOT1AE_EN;
dir = CTC_INGRESS; /*入口方向*/
value = 1; /*sec chan id*/
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);

/*15. 创建scl entry 出 offset*/
ctc_scl_group_info_t group;
uint32 group_id = 1;
sal_memset(&group,0,sizeof(ctc_scl_group_info_t));
group.type = CTC_SCL_GROUP_TYPE_NONE;
group.priority = 2;
ctcs_scl_create_group(lchip, group_id, &group);

uint32 entry_id = 1;
ctc_scl_entry_t entry;
sal_memset(&entry,0,sizeof(ctc_scl_entry_t));
entry.entry_id = entry_id;
entry.key_type = CTC_SCL_KEY_TCAM_MAC;
entry.mode = 1;
entry.action_type = CTC_SCL_ACTION_INGRESS;
ctcs_scl_add_entry(lchip, group_id, &entry);

ctc_field_key_t key_field;
mac_addr_t macsa;
mac_addr_t macsa_mask;
sal_memset(&macsa, 0, sizeof(mac_addr_t));
sal_memset(&macsa_mask, 0xff, sizeof(mac_addr_t));
sal_memset(&key_field,0,sizeof(ctc_field_key_t));
mac_sa[5]=0x1;
key_field.type = CTC_FIELD_KEY_MAC_SA;
key_field.ext_data = (void*)macsa;
key_field.ext_mask = (void*)macsa_mask;
ctcs_acl_add_key_field(lchip, entry_id, &key_field);

ctc_scl_field_action_t action;
sal_memset(&action,0,sizeof(action));
action.type = CTC_SCL_FIELD_ACTION_TYPE_DOT1AE_CHAN_ID;
action.data0 = 2;
action.data1= CTC_DOT1AE_CLEAR_TAG_SINGLE; /*skip single vlan tag*/
action.ext_data = &action.data1;
ctcs_scl_add_action_field(lchip, entry_id, &action);

uint32 entry_id_2 = 2;
ctc_scl_entry_t entry;
sal_memset(&entry,0,sizeof(ctc_scl_entry_t));
entry.entry_id = entry_id_2;
entry.key_type = CTC_SCL_KEY_TCAM_MAC;
entry.mode = 1;
entry.action_type = CTC_SCL_ACTION_INGRESS;
ctcs_scl_add_entry(lchip, group_id, &entry);

ctc_field_key_t key_field;
mac_addr_t macsa;
mac_addr_t macsa_mask;
sal_memset(&macsa, 0, sizeof(mac_addr_t));
sal_memset(&macsa_mask, 0xff, sizeof(mac_addr_t));
sal_memset(&key_field,0,sizeof(ctc_field_key_t));
mac_sa[5]=0x2;
key_field.type = CTC_FIELD_KEY_MAC_SA;
key_field.ext_data = (void*)macsa;
key_field.ext_mask = (void*)macsa_mask;
ctcs_acl_add_key_field(lchip, entry_id_2, &key_field);

ctc_scl_field_action_t action;
sal_memset(&action,0,sizeof(action));
action.type = CTC_SCL_FIELD_ACTION_TYPE_DOT1AE_CHAN_ID;
action.data0 = 2;
action.data1= CTC_DOT1AE_CLEAR_TAG_DOUBLE; /*skip double vlan tag*/
action.ext_data = &action.data1;
ctcs_scl_add_action_field(lchip, entry_id_2, &action);

ctcs_scl_install_entry(lchip, entry_id);
ctcs_scl_install_entry(lchip, entry_id_2);
```

## cloudsec解密

```c
/*1. 创建解密sec-chan*/
ctc_dot1ae_sc_t sc;
sal_memset(&sc,0,sizeof(ctc_dot1ae_sc_t));
sc.dir = CTC_DOT1AE_SC_DIR_RX;
sc.chan_id = 2; /*sec chan id*/
ctcs_dot1ae_add_sec_chan(lchip, &sc)

/*2. 更新解密chan sci*/
ctc_dot1ae_sc_t sec_chan;
uint8 sci_tmp[8] = {0};

sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));

sec_chan.chan_id = 2; /*sec chan id*/
sci_tmp[0] = 0x30;
sci_tmp[1] = 0x31;
sci_tmp[2] = 0x32;
sci_tmp[3] = 0x33;
sci_tmp[4] = 0x34;
sec_chan.ext_data = &sci_tmp[0];
sec_chan.property = CTC_DOT1AE_SC_PROP_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*3. 更新解密chan sa-cfg an 1 action*/
ctc_dot1ae_sc_t sc;
ctc_dot1ae_sa_t sa;
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 2; /*sec chan id*/
sa.an = 1;
sa.icv_error_action = CTC_EXCP_FWD_AND_TO_CPU;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*4. 更新解密chan an bitmap*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));

sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 2;
sec_chan.property = CTC_DOT1AE_SC_PROP_AN_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*5. 更新解密chan an 1 aes-key*/
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 2; /*sec chan id*/
sa.an = 1;
CTC_SET_FLAG(sa.upd_flag,CTC_DOT1AE_SA_FLAG_KEY);
sa.key[0]=0x31; /*设置aes-key*/
sa.key[1]=0x32;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*6. 更新解密chan 重传保护*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 1;
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_PROTECT_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 100;
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_WINDOW_SIZE;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*7. 端口上配置MACsec解密Chan*/
ctc_overlay_tunnel_param_t tunnel_param;
sal_memset(&tunnel_param, 0 ,sizeof(tunnel_param));
tunnel_param.type = CTC_OVERLAY_TUNNEL_TYPE_VXLAN;
tunnel_param.src_vn_id = 100;
tunnel_param.ipda.ipv4 = 1.1.1.1;
tunnel_param.ipsa.ipv4 = 2.2.2.2;
tunnel_param.action.dst_vn_id = 1000;
tunnel_param.dot1ae_chan_id = 2; /*绑定解密channel*/
ctcs_overlay_tunnel_add_tunnel(lchip, &tunnel_param);
```

## 加密配置

### P2P加密配置

P2P是指一个设备对应一个设备，只对来自一个设备的加密报文进行加密

```c
/*1. 创建加密sec-chan*/
ctc_dot1ae_sc_t  sc;
sal_memset(&sc,0,sizeof(ctc_dot1ae_sc_t));

sc.dir =  CTC_DOT1AE_SC_DIR_TX;
sc.chan_id = 1; /*sec chan id*/
ctcs_dot1ae_add_sec_chan(lchip, &sc)

/*2. 更新加密chan sci*/
ctc_dot1ae_sc_t sec_chan;
uint8 sci_tmp[8] = {0};

sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));

sec_chan.chan_id = 1; /*sec chan id*/
sci_tmp[0] = 0x30;
sci_tmp[1] = 0x31;
sci_tmp[2] = 0x32;
sci_tmp[3] = 0x33;
sci_tmp[4] = 0x34;
sec_chan.ext_data = &sci_tmp[0];
sec_chan.property = CTC_DOT1AE_SC_PROP_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*3. 更新加密chan include sci*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));

sec_chan.chan_id = 1; /*sec chan id*/
sec_chan.data = 1;
sec_chan.property = CTC_DOT1AE_SC_PROP_INCLUDE_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*4. 更新加密chan sa-cfg an 1 aes-key*/
ctc_dot1ae_sc_t sc;
ctc_dot1ae_sa_t sa;
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 1; /*sec chan id*/
sa.an = 1;
CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_NEXT_PN); /*设置next pn*/
sa.next_pn = 2;
CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_KEY);
sa.key[0]=0x31; /*设置aes-key*/
sa.key[1]=0x32;
CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_ENCRYPTION);
sa.confid_offset = 0;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*5. 更新加密chan an bitmap*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));

sec_chan.chan_id = 1; /*sec chan id*/
sec_chan.data = 2;
sec_chan.property = CTC_DOT1AE_SC_PROP_AN_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*6. 端口上配置MACsec加密Chan*/
uint32 gport =0;
uint32 prop = 0;
ctc_direction_t dir = 0;
uint32 value = 0;

gport = 1; /*端口id*/
prop = CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID;
dir = CTC_EGRESS; /*入口方向*/
value = 1;
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);

/*7. 端口上使能MACsec加密*/
gport = 1; /*端口id*/
prop = CTC_PORT_DIR_PROP_DOT1AE_EN;
dir = CTC_EGRESS; /*入口方向*/
value = 1; /*sec chan id*/
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);
```

---

## WAN MACsec加密配置

WAN MACsec 是指不对报文的二层和vlan转发数据进行加密，可以跳过vlan tag加密，加密报文在网络中还是可以基于vlan进行转发。

```c
/*1. 创建加密sec-chan*/
ctc_dot1ae_sc_t  sc;
sal_memset(&sc,0,sizeof(ctc_dot1ae_sc_t));
sc.dir =  CTC_DOT1AE_SC_DIR_TX;
sc.chan_id = 1; /*sec chan id*/
sc.clear_tag_en = 1; /*enable wan mode*/
ctcs_dot1ae_add_sec_chan(lchip, &sc)

/*2. 更新加密chan sci*/
ctc_dot1ae_sc_t sec_chan;
uint8 sci_tmp[8] = {0};

sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));

sec_chan.chan_id = 1; /*sec chan id*/
sci_tmp[0] = 0x30;
sci_tmp[1] = 0x31;
sci_tmp[2] = 0x32;
sci_tmp[3] = 0x33;
sci_tmp[4] = 0x34;
sec_chan.ext_data = &sci_tmp[0];
sec_chan.property = CTC_DOT1AE_SC_PROP_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*3. 更新加密chan include sci*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));

sec_chan.chan_id = 1; /*sec chan id*/
sec_chan.data = 1;
sec_chan.property = CTC_DOT1AE_SC_PROP_INCLUDE_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*4. 更新加密chan sa-cfg an 1 aes-key*/
ctc_dot1ae_sc_t sc;
ctc_dot1ae_sa_t sa;
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 1; /*sec chan id*/
sa.an = 1;
CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_NEXT_PN); /*设置next pn*/
sa.next_pn = 2;
CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_KEY);
sa.key[0]=0x31; /*设置aes-key*/
sa.key[1]=0x32;
CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_ENCRYPTION);
sa.confid_offset = 0;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*5. 更新加密chan an bitmap*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 1; /*sec chan id*/
sec_chan.data = 2;
sec_chan.property = CTC_DOT1AE_SC_PROP_AN_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*6. 端口上配置MACsec加密Chan*/
uint32 gport =0;
uint32 prop = 0;
ctc_direction_t dir = 0;
uint32 value = 0;

gport = 1; /*端口id*/
prop = CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID;
dir = CTC_EGRESS; /*入口方向*/
value = 1;
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);

/*7. 端口上使能MACsec加密*/
gport = 1; /*端口id*/
prop = CTC_PORT_DIR_PROP_DOT1AE_EN;
dir = CTC_EGRESS; /*入口方向*/
value = 1; /*sec chan id*/
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);

/*8. 创建acl entry 出 offset*/
uint32 group_id = 10;
ctc_acl_group_info_t group_info;
sal_memset(&group_info, 0, sizeof(ctc_acl_group_info_t));
group_info.type = CTC_ACL_GROUP_TYPE_NONE;
group_info.priority = 0;
group_info.dir = CTC_EGRESS;
ctcs_acl_create_group(lchip, group_id, &group_info);

ctc_acl_entry_t acl_entry;
uint32 entry_id = 1;
uint32 entry_id_2 = 1;
sal_memset(&acl_entry, 0, sizeof(ctc_acl_entry_t));
acl_entry.key_type = CTC_ACL_KEY_MAC;
acl_entry.entry_id = entry_id;
acl_entry.mode = 1;
ctcs_acl_add_entry(lchip, entry_id, &acl_entry);
ctcs_acl_add_entry(lchip, entry_id_2, &acl_entry);

mac_addr_t macda;
mac_addr_t macda_mask;
ctc_field_key_t key_field;
sal_memset(&macda, 0, sizeof(mac_addr_t));
sal_memset(&macda_mask, 0xff, sizeof(mac_addr_t));
sal_memset(&key_field, 0xff, sizeof(ctc_field_key_t));
macda[5]=0x2;
key_field.type = CTC_FIELD_KEY_MAC_SA;
key_field.ext_data = (void*)macda;
key_field.ext_mask = (void*)macda_mask;
ctcs_acl_add_key_field(lchip, entry_id, &key_field);
macda[5]=0x1;
ctcs_acl_add_key_field(lchip, entry_id_2, &key_field);

ctc_acl_field_action_t action_field;
sal_memset(&action_field, 0xff, sizeof(ctc_acl_field_action_t));
action_field.type = CTC_ACL_FIELD_ACTION_DOT1AE_CHAN_ID;
action_field.data0 = 2;
action_field.data1= CTC_DOT1AE_CLEAR_TAG_SINGLE; /*skip single vlan tag*/
action_field.ext_data = &action_field.data1;
ctcs_acl_add_action_field(lchip, entry_id, &action_field);
action_field.data1= CTC_DOT1AE_CLEAR_TAG_DOUBLE; /*skip double vlan tag*/
ctcs_acl_add_action_field(lchip, entry_id_2, &action_field);

ctcs_acl_install_entry(lchip, entry_id);
ctcs_acl_install_entry(lchip, entry_id_2);
```

---

## cloudsec加密

```c
/*1. 创建加密sec-chan*/
ctc_dot1ae_sc_t  sc;
sal_memset(&sc,0,sizeof(ctc_dot1ae_sc_t));
sc.dir =  CTC_DOT1AE_SC_DIR_TX;
sc.chan_id = 1; /*sec chan id*/
ctcs_dot1ae_add_sec_chan(lchip, &sc)

/*2. 更新加密chan sci*/
ctc_dot1ae_sc_t sec_chan;
uint8 sci_tmp[8] = {0};

sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));

sec_chan.chan_id = 1; /*sec chan id*/
sci_tmp[0] = 0x30;
sci_tmp[1] = 0x31;
sci_tmp[2] = 0x32;
sci_tmp[3] = 0x33;
sci_tmp[4] = 0x34;
sec_chan.ext_data = &sci_tmp[0];
sec_chan.property = CTC_DOT1AE_SC_PROP_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*3. 更新加密chan include sci*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));

sec_chan.chan_id = 1; /*sec chan id*/
sec_chan.data = 1;
sec_chan.property = CTC_DOT1AE_SC_PROP_INCLUDE_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*4. 更新加密chan sa-cfg an 1 aes-key*/
ctc_dot1ae_sc_t sc;
ctc_dot1ae_sa_t sa;
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 1; /*sec chan id*/
sa.an = 1;
CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_NEXT_PN); /*设置next pn*/
sa.next_pn = 2;
CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_KEY);
sa.key[0]=0x31; /*设置aes-key*/
sa.key[1]=0x32;
CTC_SET_FLAG(sa.upd_flag, CTC_DOT1AE_SA_FLAG_ENCRYPTION);
sa.confid_offset = 0;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*5. 更新加密chan an bitmap*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 1; /*sec chan id*/
sec_chan.data = 2;
sec_chan.property = CTC_DOT1AE_SC_PROP_AN_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*6. 创建vxlan tunnel nexthop, 并绑定dot1ae channel*/
ctc_ip_tunnel_nh_param_t nh_param;
sal_memset(&nh_param, 0, sizeof(ctc_ip_tunnel_nh_param_t));
nh_param.dsnh_offset = 10;
nh_param.mac = e.e.e;
nh_param.oif.gport = 0x0002;
nh_param.oif.oif_type = CTC_NH_OIF_TYPE_ROUTED_PORT;
nh_param.tunnel_info.tunnel_type = CTC_TUNNEL_TYPE_VXLAN_IN4;
nh_param.tunnel_info.ip_sa.ipv4 = 1.1.1.1;
nh_param.tunnel_info.ip_da.ipv4 = 2.2.2.2;
nh_param.tunnel_info.dscp_or_tos = 0;
nh_param.tunnel_info.dscp_select = 0;
nh_param.tunnel_info.ttl = 10;
nh_param.tunnel_info.flag |= CTC_IP_NH_TUNNEL_FLAG_MAP_TTL;
nh_param.tunnel_info.flag |= CTC_IP_NH_TUNNEL_FLAG_STRIP_VLAN;
nh_param.tunnel_info.dot1ae_chan_id = 1; /*绑定到channel 1*/
ctcs_nh_add_ip_tunnel(lchip, 10, &nh_param);
```

## stats

### 基于channel统计

用于P2P模式

```c
/*1. 创建解密sec-chan*/
ctc_dot1ae_sc_t  sc;
sal_memset(&sc,0,sizeof(ctc_dot1ae_sc_t));
sc.dir =  CTC_DOT1AE_SC_DIR_RX;
sc.chan_id = 2; /*sec chan id*/
ctcs_dot1ae_add_sec_chan(lchip, &sc)

/*2. 更新解密chan sci*/
ctc_dot1ae_sc_t sec_chan;
uint8 sci_tmp[8] = {0};

sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));

sec_chan.chan_id = 2; /*sec chan id*/
sci_tmp[0] = 0x30;
sci_tmp[1] = 0x31;
sci_tmp[2] = 0x32;
sci_tmp[3] = 0x33;
sci_tmp[4] = 0x34;
sec_chan.ext_data = &sci_tmp[0];
sec_chan.property = CTC_DOT1AE_SC_PROP_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*3. 更新解密chan sa-cfg an 1 action*/
ctc_dot1ae_sc_t sc;
ctc_dot1ae_sa_t sa;
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 2; /*sec chan id*/
sa.an = 1;
sa.icv_error_action = CTC_EXCP_FWD_AND_TO_CPU;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*4. 更新解密chan an bitmap*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 2;
sec_chan.property = CTC_DOT1AE_SC_PROP_AN_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*5. 更新解密chan an 1 aes-key*/
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 2; /*sec chan id*/
sa.an = 1;
CTC_SET_FLAG(sa.upd_flag,CTC_DOT1AE_SA_FLAG_KEY);
sa.key[0]=0x31; /*设置aes-key*/
sa.key[1]=0x32;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*6. 更新解密chan 重传保护*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 1;
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_PROTECT_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 100;
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_WINDOW_SIZE;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*7. 端口上配置MACsec解密Chan*/
uint32 gport =0;
uint32 prop = 0;
ctc_direction_t dir = 0;
uint32 value = 0;

gport = 1; /*端口id*/
prop = CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID;
dir = CTC_INGRESS; /*入口方向*/
value = 2;
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);

/*8. 端口上使能MACsec*/
gport = 1; /*端口id*/
prop = CTC_PORT_DIR_PROP_DOT1AE_EN;
dir = CTC_INGRESS; /*入口方向*/
value = 1; /*sec chan id*/
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);

/*9. 获取 channel 解密数据信息*/
ctc_dot1ae_stats_t stats_info;
sal_memset(&stats_info, 0, sizeof(ctc_dot1ae_stats_t));
ctcs_dot1ae_get_stats(lchip, 2, &stats_info);
```

---

### 基于port stats

用于P2MP模式

```c
/*1. 创建解密sec-chan 2*/
ctc_dot1ae_sc_t  sc;
sal_memset(&sc,0,sizeof(ctc_dot1ae_sc_t));
sc.dir =  CTC_DOT1AE_SC_DIR_RX;
sc.chan_id = 2; /*sec chan id*/
sc.is_p2mp = 1; /*enable p2mp mode*/
ctcs_dot1ae_add_sec_chan(lchip, &sc);

/*2. 更新解密chan 2 sci*/
ctc_dot1ae_sc_t sec_chan;
uint8 sci_tmp[8] = {0};
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sci_tmp[0] = 0x30;
sci_tmp[1] = 0x31;
sci_tmp[2] = 0x32;
sci_tmp[3] = 0x33;
sci_tmp[4] = 0x34;
sec_chan.ext_data = &sci_tmp[0];
sec_chan.property = CTC_DOT1AE_SC_PROP_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*3. 创建解密sec-chan 3*/
sal_memset(&sc,0,sizeof(ctc_dot1ae_sc_t));
sc.dir =  CTC_DOT1AE_SC_DIR_RX;
sc.chan_id = 3; /*sec chan id*/
sc.is_p2mp = 1; /*enable p2mp mode*/
ctcs_dot1ae_add_sec_chan(lchip, &sc);

/*4. 更新解密chan 3 sci*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 3; /*sec chan id*/
sci_tmp[0] = 0x10;
sci_tmp[1] = 0x11;
sci_tmp[2] = 0x12;
sci_tmp[3] = 0x13;
sci_tmp[4] = 0x14;
sec_chan.ext_data = &sci_tmp[0];
sec_chan.property = CTC_DOT1AE_SC_PROP_SCI;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*5. 更新解密chan 2 sa-cfg an 1 action*/
ctc_dot1ae_sc_t sc;
ctc_dot1ae_sa_t sa;
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 2; /*sec chan id*/
sa.an = 1;
sa.icv_error_action = CTC_EXCP_FWD_AND_TO_CPU;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*6. 更新解密chan 2 an bitmap*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 2;
sec_chan.property = CTC_DOT1AE_SC_PROP_AN_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*7. 更新解密chan 1 aes-key*/
sal_memset(&sc, 0, sizeof(ctc_dot1ae_sc_t));
sal_memset(&sa, 0, sizeof(ctc_dot1ae_sa_t));
sc.ext_data = &sa;
sc.property = CTC_DOT1AE_SC_PROP_SA_CFG;

sc.chan_id = 2; /*sec chan id*/
sa.an = 1;
CTC_SET_FLAG(sa.upd_flag,CTC_DOT1AE_SA_FLAG_KEY);
sa.key[0]=0x31; /*设置aes-key*/
sa.key[1]=0x32;
ctcs_dot1ae_update_sec_chan(lchip, &sc);

/*8. 更新解密chan 重传保护*/
sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 1;
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_PROTECT_EN;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

sal_memset(&sec_chan, 0, sizeof(ctc_dot1ae_sc_t));
sec_chan.chan_id = 2; /*sec chan id*/
sec_chan.data = 100;
sec_chan.property = CTC_DOT1AE_SC_PROP_REPLAY_WINDOW_SIZE;
ctcs_dot1ae_update_sec_chan(lchip, &sec_chan);

/*13. 端口上配置MACsec解密Chan 2和3*/
uint32 gport =0;
uint32 prop = 0;
ctc_direction_t dir = 0;
uint32 value = 0;

gport = 1; /*端口id*/
prop = CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID;
dir = CTC_INGRESS; /*入口方向*/
value = 2;
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);

gport = 1; /*端口id*/
prop = CTC_PORT_DIR_PROP_DOT1AE_CHAN_ID;
dir = CTC_INGRESS; /*入口方向*/
value = 3;
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);

/*14. 端口上使能MACsec*/
gport = 1; /*端口id*/
prop = CTC_PORT_DIR_PROP_DOT1AE_EN;
dir = CTC_INGRESS; /*入口方向*/
value = 1; /*sec chan id*/
ctcs_port_set_direction_property(lchip, gport, prop, dir, value);

ctc_dot1ae_an_stats_t stats_info;
sal_memset(&stats_info, 0, sizeof(ctc_dot1ae_an_stats_t));
ctcs_port_get_direction_property(lchip,
    gport, CTC_PORT_DIR_PROP_DOT1AE_STATICS,
    CTC_INGRESS, (void*)&stats_info);
```
