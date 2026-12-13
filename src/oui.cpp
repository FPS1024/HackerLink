#include "../include/app.h"

// ==========================================================
// OUI table.
//
// Only the prefixes that show up around a person are listed. Adding a vendor
// is one line, and an unknown prefix is "?" rather than a guess: a wrong name
// on a security screen is worse than no name.
//
// Linear search is deliberate. The table is small, it is read a handful of
// times per frame, and keeping it sorted would only matter if it were ten
// times larger.
// ==========================================================

struct OuiEntry {
  uint32_t    prefix;
  const char* name;
};

static const OuiEntry OUI_TABLE[] = {

  // Apple
  { 0x001CB3, "APPLE" },    { 0x003EE1, "APPLE" },    { 0x006D52, "APPLE" },
  { 0x0452F3, "APPLE" },    { 0x0C74C2, "APPLE" },    { 0x28CFE9, "APPLE" },
  { 0x3C0754, "APPLE" },    { 0x542696, "APPLE" },    { 0x5CF938, "APPLE" },
  { 0x600308, "APPLE" },    { 0x64B9E8, "APPLE" },    { 0x705681, "APPLE" },
  { 0x7831C1, "APPLE" },    { 0x7CD1C3, "APPLE" },    { 0x8C8590, "APPLE" },
  { 0xA483E7, "APPLE" },    { 0xA8667F, "APPLE" },    { 0xACBC32, "APPLE" },
  { 0xB8E856, "APPLE" },    { 0xD0817A, "APPLE" },    { 0xF01898, "APPLE" },

  // Samsung
  { 0x0012FB, "SAMSUNG" },  { 0x001599, "SAMSUNG" },  { 0x001D25, "SAMSUNG" },
  { 0x002119, "SAMSUNG" },  { 0x002637, "SAMSUNG" },  { 0x08373D, "SAMSUNG" },
  { 0x0C715D, "SAMSUNG" },  { 0x183A2D, "SAMSUNG" },  { 0x28395E, "SAMSUNG" },
  { 0x3423BA, "SAMSUNG" },  { 0x38AA3C, "SAMSUNG" },  { 0x400E85, "SAMSUNG" },
  { 0x444E1A, "SAMSUNG" },  { 0x4C3C16, "SAMSUNG" },  { 0x503275, "SAMSUNG" },
  { 0x54880E, "SAMSUNG" },  { 0x58AD12, "SAMSUNG" },  { 0x5C0A5B, "SAMSUNG" },
  { 0x606BBD, "SAMSUNG" },  { 0x64B853, "SAMSUNG" },  { 0x68EBAE, "SAMSUNG" },
  { 0x70F927, "SAMSUNG" },  { 0x781FDB, "SAMSUNG" },  { 0x7825AD, "SAMSUNG" },
  { 0x7C0BC6, "SAMSUNG" },  { 0x843838, "SAMSUNG" },  { 0x8C71F8, "SAMSUNG" },
  { 0x90187C, "SAMSUNG" },  { 0x94350A, "SAMSUNG" },  { 0x988389, "SAMSUNG" },
  { 0xA00798, "SAMSUNG" },  { 0xA0821F, "SAMSUNG" },  { 0xA4EBD3, "SAMSUNG" },
  { 0xA80600, "SAMSUNG" },  { 0xB0DF3A, "SAMSUNG" },  { 0xB43A28, "SAMSUNG" },
  { 0xB85E7B, "SAMSUNG" },  { 0xBC1485, "SAMSUNG" },  { 0xC0BDD1, "SAMSUNG" },
  { 0xC44202, "SAMSUNG" },  { 0xC80CC8, "SAMSUNG" },  { 0xCC07AB, "SAMSUNG" },
  { 0xD022BE, "SAMSUNG" },  { 0xD487D8, "SAMSUNG" },  { 0xD857EF, "SAMSUNG" },
  { 0xDC7144, "SAMSUNG" },  { 0xE440E2, "SAMSUNG" },  { 0xE8039A, "SAMSUNG" },
  { 0xEC1F72, "SAMSUNG" },  { 0xF025B7, "SAMSUNG" },  { 0xF409D8, "SAMSUNG" },
  { 0xF8042E, "SAMSUNG" },  { 0xFCA13E, "SAMSUNG" },

  // Xiaomi
  { 0x009EC8, "XIAOMI" },   { 0x0C1DAF, "XIAOMI" },   { 0x102AB3, "XIAOMI" },
  { 0x14F65A, "XIAOMI" },   { 0x185936, "XIAOMI" },   { 0x2034FB, "XIAOMI" },
  { 0x286C07, "XIAOMI" },   { 0x2C4138, "XIAOMI" },   { 0x34CE00, "XIAOMI" },
  { 0x38A4ED, "XIAOMI" },   { 0x3CBDD8, "XIAOMI" },   { 0x40313C, "XIAOMI" },
  { 0x4882F2, "XIAOMI" },   { 0x4C49E3, "XIAOMI" },   { 0x508F4C, "XIAOMI" },
  { 0x5448E6, "XIAOMI" },   { 0x584498, "XIAOMI" },   { 0x5CCA1A, "XIAOMI" },
  { 0x60AB67, "XIAOMI" },   { 0x640980, "XIAOMI" },   { 0x68DFDD, "XIAOMI" },
  { 0x6C5D63, "XIAOMI" },   { 0x705A9E, "XIAOMI" },   { 0x742344, "XIAOMI" },
  { 0x7802F8, "XIAOMI" },   { 0x7C1DD9, "XIAOMI" },   { 0x80AD16, "XIAOMI" },
  { 0x8CBEBE, "XIAOMI" },   { 0x9078B2, "XIAOMI" },   { 0x94E23C, "XIAOMI" },
  { 0x98FAE3, "XIAOMI" },   { 0x9C99A0, "XIAOMI" },   { 0xA086C6, "XIAOMI" },
  { 0xA45046, "XIAOMI" },   { 0xA89CED, "XIAOMI" },   { 0xACC1EE, "XIAOMI" },
  { 0xB0E235, "XIAOMI" },   { 0xB40FB3, "XIAOMI" },   { 0xB841A4, "XIAOMI" },
  { 0xBC7574, "XIAOMI" },   { 0xC0EEFB, "XIAOMI" },   { 0xC40BCB, "XIAOMI" },
  { 0xC8478C, "XIAOMI" },   { 0xCC2D1B, "XIAOMI" },   { 0xD09466, "XIAOMI" },
  { 0xD4970B, "XIAOMI" },   { 0xD83214, "XIAOMI" },   { 0xDC446D, "XIAOMI" },
  { 0xE00C7F, "XIAOMI" },   { 0xE4AAEC, "XIAOMI" },   { 0xE8ABFA, "XIAOMI" },
  { 0xF0B429, "XIAOMI" },   { 0xF48B32, "XIAOMI" },   { 0xF8A45F, "XIAOMI" },
  { 0xFC64BA, "XIAOMI" },

  // Huawei
  { 0x001E10, "HUAWEI" },   { 0x00259E, "HUAWEI" },   { 0x00464B, "HUAWEI" },
  { 0x005A13, "HUAWEI" },   { 0x00664B, "HUAWEI" },   { 0x009ACD, "HUAWEI" },
  { 0x04021F, "HUAWEI" },   { 0x04BD70, "HUAWEI" },   { 0x04F938, "HUAWEI" },
  { 0x0819A6, "HUAWEI" },   { 0x086361, "HUAWEI" },   { 0x087A4C, "HUAWEI" },
  { 0x0C3796, "HUAWEI" },   { 0x0C96BF, "HUAWEI" },   { 0x104780, "HUAWEI" },
  { 0x10C61F, "HUAWEI" },   { 0x143004, "HUAWEI" },   { 0x145F94, "HUAWEI" },
  { 0x14B968, "HUAWEI" },   { 0x185A58, "HUAWEI" },   { 0x18C58A, "HUAWEI" },
  { 0x1C151F, "HUAWEI" },   { 0x1C1D67, "HUAWEI" },   { 0x200BC7, "HUAWEI" },
  { 0x202BC1, "HUAWEI" },   { 0x20F3A3, "HUAWEI" },   { 0x246968, "HUAWEI" },
  { 0x24DBAC, "HUAWEI" },   { 0x283152, "HUAWEI" },   { 0x283CE4, "HUAWEI" },
  { 0x285FDB, "HUAWEI" },   { 0x286ED4, "HUAWEI" },   { 0x2C55D3, "HUAWEI" },
  { 0x2CAB00, "HUAWEI" },   { 0x308730, "HUAWEI" },   { 0x30D17E, "HUAWEI" },
  { 0x346BD3, "HUAWEI" },   { 0x34A84E, "HUAWEI" },   { 0x384C4F, "HUAWEI" },
  { 0x38F889, "HUAWEI" },   { 0x3C4711, "HUAWEI" },   { 0x3CDFBD, "HUAWEI" },
  { 0x404D8E, "HUAWEI" },   { 0x40CBA8, "HUAWEI" },   { 0x446A2E, "HUAWEI" },
  { 0x447654, "HUAWEI" },   { 0x480031, "HUAWEI" },   { 0x4846FB, "HUAWEI" },
  { 0x486276, "HUAWEI" },   { 0x48DB50, "HUAWEI" },   { 0x4C1FCC, "HUAWEI" },
  { 0x4C5499, "HUAWEI" },   { 0x4C8BEF, "HUAWEI" },   { 0x4CB16C, "HUAWEI" },
  { 0x5001BB, "HUAWEI" },   { 0x509F27, "HUAWEI" },   { 0x50A72B, "HUAWEI" },
  { 0x5425EA, "HUAWEI" },   { 0x5439DF, "HUAWEI" },   { 0x548998, "HUAWEI" },
  { 0x54A51B, "HUAWEI" },   { 0x582AF7, "HUAWEI" },   { 0x5C4CA9, "HUAWEI" },
  { 0x5C7D5E, "HUAWEI" },   { 0x5CA39D, "HUAWEI" },   { 0x5CB395, "HUAWEI" },
  { 0x60DE44, "HUAWEI" },   { 0x643E8C, "HUAWEI" },   { 0x64A651, "HUAWEI" },
  { 0x683E34, "HUAWEI" },   { 0x68A0F6, "HUAWEI" },   { 0x6C92BF, "HUAWEI" },
  { 0x7054F5, "HUAWEI" },   { 0x70723C, "HUAWEI" },   { 0x707BE8, "HUAWEI" },
  { 0x70A8E3, "HUAWEI" },   { 0x74882A, "HUAWEI" },   { 0x781DFA, "HUAWEI" },
  { 0x784B87, "HUAWEI" },   { 0x78D752, "HUAWEI" },   { 0x7C11BE, "HUAWEI" },
  { 0x7C6097, "HUAWEI" },   { 0x7CA177, "HUAWEI" },   { 0x80B686, "HUAWEI" },
  { 0x80D09B, "HUAWEI" },   { 0x80FB06, "HUAWEI" },   { 0x845B12, "HUAWEI" },
  { 0x84A8E4, "HUAWEI" },   { 0x8828B3, "HUAWEI" },   { 0x8853D4, "HUAWEI" },
  { 0x88E3AB, "HUAWEI" },   { 0x8C34FD, "HUAWEI" },   { 0x8CE117, "HUAWEI" },
  { 0x9017AC, "HUAWEI" },   { 0x90671C, "HUAWEI" },   { 0x90E7C4, "HUAWEI" },
  { 0x94049C, "HUAWEI" },   { 0x940E6B, "HUAWEI" },   { 0x94DBDA, "HUAWEI" },
  { 0x98E7F5, "HUAWEI" },   { 0x9C28EF, "HUAWEI" },   { 0x9C741A, "HUAWEI" },
  { 0xA08CF8, "HUAWEI" },   { 0xA0F3C1, "HUAWEI" },   { 0xA47174, "HUAWEI" },
  { 0xA4C64F, "HUAWEI" },   { 0xA89C78, "HUAWEI" },   { 0xAC4E91, "HUAWEI" },
  { 0xACE215, "HUAWEI" },   { 0xB05B67, "HUAWEI" },   { 0xB08991, "HUAWEI" },
  { 0xB0E5ED, "HUAWEI" },   { 0xB41513, "HUAWEI" },   { 0xB4CD27, "HUAWEI" },
  { 0xB808CF, "HUAWEI" },   { 0xB8BC1B, "HUAWEI" },   { 0xBC25E0, "HUAWEI" },
  { 0xBC7670, "HUAWEI" },   { 0xC07009, "HUAWEI" },   { 0xC40528, "HUAWEI" },
  { 0xC486E9, "HUAWEI" },   { 0xC894BB, "HUAWEI" },   { 0xCCA223, "HUAWEI" },
  { 0xD02DB3, "HUAWEI" },   { 0xD07AB5, "HUAWEI" },   { 0xD46A6A, "HUAWEI" },
  { 0xD4B110, "HUAWEI" },   { 0xD8490B, "HUAWEI" },   { 0xDCD2FC, "HUAWEI" },
  { 0xE0247F, "HUAWEI" },   { 0xE09796, "HUAWEI" },   { 0xE4A7C5, "HUAWEI" },
  { 0xE8088B, "HUAWEI" },   { 0xEC233D, "HUAWEI" },   { 0xECCB30, "HUAWEI" },
  { 0xF04347, "HUAWEI" },   { 0xF4559C, "HUAWEI" },   { 0xF48E92, "HUAWEI" },
  { 0xF80113, "HUAWEI" },   { 0xF83DFF, "HUAWEI" },   { 0xFC48EF, "HUAWEI" },
  { 0xFCE33C, "HUAWEI" },

  // Intel
  { 0x001B21, "INTEL" },    { 0x001E64, "INTEL" },    { 0x00216A, "INTEL" },
  { 0x0024D7, "INTEL" },    { 0x3CA9F4, "INTEL" },    { 0x5C514F, "INTEL" },
  { 0x7C7A91, "INTEL" },    { 0x8C1645, "INTEL" },    { 0x9CB6D0, "INTEL" },
  { 0xA08869, "INTEL" },    { 0xB46BFC, "INTEL" },    { 0xCC2F71, "INTEL" },
  { 0xE4A471, "INTEL" },    { 0xF8633F, "INTEL" },

  // Espressif (ESP8266 / ESP32)
  { 0x240AC4, "ESPRESSIF" },{ 0x246F28, "ESPRESSIF" },{ 0x2C3AE8, "ESPRESSIF" },
  { 0x30AEA4, "ESPRESSIF" },{ 0x3C6105, "ESPRESSIF" },{ 0x3C71BF, "ESPRESSIF" },
  { 0x483FDA, "ESPRESSIF" },{ 0x4C11AE, "ESPRESSIF" },{ 0x545AA6, "ESPRESSIF" },
  { 0x5CCF7F, "ESPRESSIF" },{ 0x600194, "ESPRESSIF" },{ 0x68C63A, "ESPRESSIF" },
  { 0x7C9EBD, "ESPRESSIF" },{ 0x80646F, "ESPRESSIF" },{ 0x840D8E, "ESPRESSIF" },
  { 0x84F3EB, "ESPRESSIF" },{ 0x8CAAB5, "ESPRESSIF" },{ 0x90380C, "ESPRESSIF" },
  { 0xA020A6, "ESPRESSIF" },{ 0xA4CF12, "ESPRESSIF" },{ 0xAC67B2, "ESPRESSIF" },
  { 0xB4E62D, "ESPRESSIF" },{ 0xBCDDC2, "ESPRESSIF" },{ 0xC44F33, "ESPRESSIF" },
  { 0xC82B96, "ESPRESSIF" },{ 0xCC50E3, "ESPRESSIF" },{ 0xD8A01D, "ESPRESSIF" },
  { 0xDC4F22, "ESPRESSIF" },{ 0xE09806, "ESPRESSIF" },{ 0xECFABC, "ESPRESSIF" },
  { 0xF008D1, "ESPRESSIF" },{ 0xF4CFA2, "ESPRESSIF" },{ 0xFCF5C4, "ESPRESSIF" },

  // TP-Link
  { 0x001D0F, "TP-LINK" },  { 0x0023CD, "TP-LINK" },  { 0x002719, "TP-LINK" },
  { 0x085700, "TP-LINK" },  { 0x0C8063, "TP-LINK" },  { 0x1027F5, "TP-LINK" },
  { 0x14CC20, "TP-LINK" },  { 0x18A6F7, "TP-LINK" },  { 0x1C3BF3, "TP-LINK" },
  { 0x30B5C2, "TP-LINK" },  { 0x3460F9, "TP-LINK" },  { 0x388345, "TP-LINK" },
  { 0x3C46D8, "TP-LINK" },  { 0x40ED00, "TP-LINK" },  { 0x488F5A, "TP-LINK" },
  { 0x4CE173, "TP-LINK" },  { 0x50C7BF, "TP-LINK" },  { 0x54C80F, "TP-LINK" },
  { 0x5C63BF, "TP-LINK" },  { 0x6032B1, "TP-LINK" },  { 0x6466B3, "TP-LINK" },
  { 0x68FF7B, "TP-LINK" },  { 0x6C5AB0, "TP-LINK" },  { 0x704F57, "TP-LINK" },
  { 0x74DA88, "TP-LINK" },  { 0x784476, "TP-LINK" },  { 0x7C8BCA, "TP-LINK" },
  { 0x80EA96, "TP-LINK" },  { 0x8416F9, "TP-LINK" },  { 0x882593, "TP-LINK" },
  { 0x8CA6DF, "TP-LINK" },  { 0x90F652, "TP-LINK" },  { 0x940C6D, "TP-LINK" },
  { 0x98DAC4, "TP-LINK" },  { 0x9CA615, "TP-LINK" },  { 0xA42BB0, "TP-LINK" },
  { 0xA8574E, "TP-LINK" },  { 0xAC84C6, "TP-LINK" },  { 0xB0487A, "TP-LINK" },
  { 0xB0BE76, "TP-LINK" },  { 0xB4B024, "TP-LINK" },  { 0xB8F883, "TP-LINK" },
  { 0xBC4699, "TP-LINK" },  { 0xC025E9, "TP-LINK" },  { 0xC4E984, "TP-LINK" },
  { 0xC80E14, "TP-LINK" },  { 0xCC32E5, "TP-LINK" },  { 0xD0768F, "TP-LINK" },
  { 0xD46E0E, "TP-LINK" },  { 0xD807B6, "TP-LINK" },  { 0xE005C5, "TP-LINK" },
  { 0xE4C32A, "TP-LINK" },  { 0xE848B8, "TP-LINK" },  { 0xEC086B, "TP-LINK" },
  { 0xEC888F, "TP-LINK" },  { 0xF4F26D, "TP-LINK" },  { 0xF8D111, "TP-LINK" },
  { 0xFC7C02, "TP-LINK" },

  // Netgear
  { 0x00095B, "NETGEAR" },  { 0x000FB5, "NETGEAR" },  { 0x00146C, "NETGEAR" },
  { 0x00184D, "NETGEAR" },  { 0x001B2F, "NETGEAR" },  { 0x001E2A, "NETGEAR" },
  { 0x00223F, "NETGEAR" },  { 0x0024B2, "NETGEAR" },  { 0x0026F2, "NETGEAR" },
  { 0x200CC8, "NETGEAR" },  { 0x204E7F, "NETGEAR" },  { 0x28C68E, "NETGEAR" },
  { 0x2CB05D, "NETGEAR" },  { 0x30469A, "NETGEAR" },  { 0x4C60DE, "NETGEAR" },
  { 0x841B5E, "NETGEAR" },  { 0x9C3DCF, "NETGEAR" },  { 0xA00460, "NETGEAR" },
  { 0xA040A0, "NETGEAR" },  { 0xB03956, "NETGEAR" },  { 0xC03F0E, "NETGEAR" },
  { 0xC43DC7, "NETGEAR" },  { 0xE0469A, "NETGEAR" },  { 0xE4F4C6, "NETGEAR" },
  { 0xE8FCAF, "NETGEAR" },  { 0xF87394, "NETGEAR" },  { 0xFC5B39, "NETGEAR" },

  // D-Link
  { 0x00055D, "D-LINK" },   { 0x000D88, "D-LINK" },   { 0x000F3D, "D-LINK" },
  { 0x001195, "D-LINK" },   { 0x001346, "D-LINK" },   { 0x0015E9, "D-LINK" },
  { 0x00179A, "D-LINK" },   { 0x00195B, "D-LINK" },   { 0x001B11, "D-LINK" },
  { 0x001CF0, "D-LINK" },   { 0x001E58, "D-LINK" },   { 0x002191, "D-LINK" },
  { 0x0022B0, "D-LINK" },   { 0x002401, "D-LINK" },   { 0x00265A, "D-LINK" },
  { 0x1C7EE5, "D-LINK" },   { 0x28107B, "D-LINK" },   { 0x340804, "D-LINK" },
  { 0x3C1E04, "D-LINK" },   { 0x409BCD, "D-LINK" },   { 0x5CD998, "D-LINK" },
  { 0x744401, "D-LINK" },   { 0x78321B, "D-LINK" },   { 0x84C9B2, "D-LINK" },
  { 0x9094E4, "D-LINK" },   { 0x9CD643, "D-LINK" },   { 0xA0AB1B, "D-LINK" },
  { 0xACF1DF, "D-LINK" },   { 0xB0C554, "D-LINK" },   { 0xB8A386, "D-LINK" },
  { 0xC412F5, "D-LINK" },   { 0xC8BE19, "D-LINK" },   { 0xCCB255, "D-LINK" },
  { 0xD8FEE3, "D-LINK" },   { 0xDC0B34, "D-LINK" },   { 0xE01CFC, "D-LINK" },
  { 0xE46F13, "D-LINK" },   { 0xEC2280, "D-LINK" },   { 0xF07D68, "D-LINK" },
  { 0xF48CEB, "D-LINK" },   { 0xFC7516, "D-LINK" },

  // ASUS
  { 0x000C6E, "ASUS" },     { 0x000EA6, "ASUS" },     { 0x00112F, "ASUS" },
  { 0x0013D4, "ASUS" },     { 0x0015F2, "ASUS" },     { 0x001731, "ASUS" },
  { 0x0018F3, "ASUS" },     { 0x001A92, "ASUS" },     { 0x001BFC, "ASUS" },
  { 0x001D60, "ASUS" },     { 0x001E8C, "ASUS" },     { 0x001FC6, "ASUS" },
  { 0x002215, "ASUS" },     { 0x002354, "ASUS" },     { 0x00248C, "ASUS" },
  { 0x002618, "ASUS" },     { 0x04D4C4, "ASUS" },     { 0x08606E, "ASUS" },
  { 0x0C9D92, "ASUS" },     { 0x10BF48, "ASUS" },     { 0x14DAE9, "ASUS" },
  { 0x1C872C, "ASUS" },     { 0x20CF30, "ASUS" },     { 0x244BFE, "ASUS" },
  { 0x2C56DC, "ASUS" },     { 0x2CFDA1, "ASUS" },     { 0x305A3A, "ASUS" },
  { 0x38D547, "ASUS" },     { 0x3C7C3F, "ASUS" },     { 0x40167E, "ASUS" },
  { 0x44ADD9, "ASUS" },     { 0x485B39, "ASUS" },     { 0x4CEDFB, "ASUS" },
  { 0x50465D, "ASUS" },     { 0x5404A6, "ASUS" },     { 0x581122, "ASUS" },
  { 0x6045CB, "ASUS" },     { 0x704D7B, "ASUS" },     { 0x74D02B, "ASUS" },
  { 0x7824AF, "ASUS" },     { 0x7C10C9, "ASUS" },     { 0x801F02, "ASUS" },
  { 0x88D7F6, "ASUS" },     { 0x8C89A5, "ASUS" },     { 0x902B34, "ASUS" },
  { 0x9C5C8E, "ASUS" },     { 0xA0369F, "ASUS" },     { 0xAC220B, "ASUS" },
  { 0xAC9E17, "ASUS" },     { 0xB06EBF, "ASUS" },     { 0xB42E99, "ASUS" },
  { 0xBCAEC5, "ASUS" },     { 0xC86000, "ASUS" },     { 0xCC2DE0, "ASUS" },
  { 0xD017C2, "ASUS" },     { 0xD45D64, "ASUS" },     { 0xD850E6, "ASUS" },
  { 0xDC2C26, "ASUS" },     { 0xE03F49, "ASUS" },     { 0xF02F74, "ASUS" },
  { 0xF46D04, "ASUS" },     { 0xF832E4, "ASUS" },     { 0xFC3497, "ASUS" },

  // Cisco / Linksys
  { 0x00000C, "CISCO" },    { 0x001AA1, "CISCO" },    { 0x001B0C, "CISCO" },
  { 0x001C0E, "CISCO" },    { 0x001D45, "CISCO" },    { 0x001E13, "CISCO" },
  { 0x001F6C, "CISCO" },    { 0x0021A0, "CISCO" },    { 0x002290, "CISCO" },
  { 0x002304, "CISCO" },    { 0x002414, "CISCO" },    { 0x002545, "CISCO" },
  { 0x00260B, "CISCO" },    { 0x002699, "CISCO" },    { 0x00270D, "CISCO" },

  // Ubiquiti
  { 0x00156D, "UBIQUITI" }, { 0x002722, "UBIQUITI" }, { 0x0418D6, "UBIQUITI" },
  { 0x245A4C, "UBIQUITI" }, { 0x44D9E7, "UBIQUITI" }, { 0x68D79A, "UBIQUITI" },
  { 0x7483C2, "UBIQUITI" }, { 0x788A20, "UBIQUITI" }, { 0x802AA8, "UBIQUITI" },
  { 0xB4FBE4, "UBIQUITI" }, { 0xDC9FDB, "UBIQUITI" }, { 0xF09FC2, "UBIQUITI" },
  { 0xFCECDA, "UBIQUITI" },

  // Raspberry Pi
  { 0xB827EB, "RPI" },      { 0xDCA632, "RPI" },      { 0xE45F01, "RPI" },
  { 0x28CDC1, "RPI" },      { 0xD83ADD, "RPI" },

  // Google
  { 0x3C5AB4, "GOOGLE" },   { 0x94EB2C, "GOOGLE" },   { 0xA47733, "GOOGLE" },
  { 0xF4F5D8, "GOOGLE" },   { 0x546009, "GOOGLE" },   { 0x6CADF8, "GOOGLE" },

  // Amazon
  { 0x00FC8B, "AMAZON" },   { 0x08849D, "AMAZON" },   { 0x0C47C9, "AMAZON" },
  { 0x18742E, "AMAZON" },   { 0x34D270, "AMAZON" },   { 0x40B4CD, "AMAZON" },
  { 0x44650D, "AMAZON" },   { 0x50DCE7, "AMAZON" },   { 0x6837E9, "AMAZON" },
  { 0x74C246, "AMAZON" },   { 0x84D6D0, "AMAZON" },   { 0xA002DC, "AMAZON" },
  { 0xB47C9C, "AMAZON" },   { 0xF0272D, "AMAZON" },   { 0xFC65DE, "AMAZON" },

  // Sony
  { 0x0013A9, "SONY" },     { 0x001DBA, "SONY" },     { 0x0024BE, "SONY" },
  { 0x30F9ED, "SONY" },     { 0x544249, "SONY" },     { 0x78843C, "SONY" },
  { 0xFC0FE6, "SONY" },

  // Realtek / MediaTek / Qualcomm / TI
  { 0x00E04C, "REALTEK" },  { 0x08BEAC, "REALTEK" },  { 0x107B44, "REALTEK" },
  { 0x18C086, "REALTEK" },
  { 0x000C43, "MEDIATEK" },
  { 0x00037F, "QUALCOMM" },
  { 0x00124B, "TI" },       { 0x0017E9, "TI" },       { 0x001AB6, "TI" },
  { 0x001B66, "TI" },       { 0x001EAC, "TI" },       { 0x0022A5, "TI" },
  { 0x0024BA, "TI" },

  // Microsoft / Nintendo
  { 0x0050F2, "MICROSOFT" },{ 0x281878, "MICROSOFT" },{ 0x7C1E52, "MICROSOFT" },
  { 0x985FD3, "MICROSOFT" },{ 0xC83F26, "MICROSOFT" },
  { 0x0009BF, "NINTENDO" }, { 0x0017AB, "NINTENDO" }, { 0x00191D, "NINTENDO" },
  { 0x001B7A, "NINTENDO" }, { 0x001E35, "NINTENDO" }, { 0x0021BD, "NINTENDO" },
  { 0x00224C, "NINTENDO" }, { 0x0023CC, "NINTENDO" }, { 0x0024F3, "NINTENDO" },
  { 0x002659, "NINTENDO" }, { 0x58BDA3, "NINTENDO" }, { 0x78A2A0, "NINTENDO" },
  { 0x98B6E9, "NINTENDO" }, { 0x9CE635, "NINTENDO" }, { 0xB8AE6E, "NINTENDO" },
  { 0xCC9E00, "NINTENDO" }, { 0xE00F30, "NINTENDO" }, { 0xE0E751, "NINTENDO" },
};

const char* ouiVendor(const uint8_t* mac) {

  if (mac == nullptr) {
    return "?";
  }

  uint32_t prefix = ((uint32_t)mac[0] << 16) |
                    ((uint32_t)mac[1] << 8) |
                    (uint32_t)mac[2];

  for (unsigned i = 0; i < sizeof(OUI_TABLE) / sizeof(OUI_TABLE[0]); i++) {

    if (OUI_TABLE[i].prefix == prefix) {
      return OUI_TABLE[i].name;
    }
  }

  return "?";
}

bool ouiRandomMac(const uint8_t* mac) {

  if (mac == nullptr) {
    return false;
  }

  // Bit 1 of the first octet: locally administered. Phones enable this when
  // they rotate the address they probe with, which is why the vendor table
  // often has nothing to say about a probe request.
  return (mac[0] & 0x02) != 0;
}
