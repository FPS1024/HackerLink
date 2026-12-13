#ifndef HL_PLUGIN_H
#define HL_PLUGIN_H

#include <stdint.h>

#include "hl_app.h"

// ==========================================================
// Declarative plugins (16 MB profile only).
//
// A plugin is data, not code: a manifest that names a title and a list of
// text lines. The firmware supplies one generic app that renders the lines
// through the scene ABI, so an installed plugin can never execute native code,
// never needs relocation, and cannot break the ABI checks the loader already
// performs.
//
// Package layout (little endian):
//
//   offset  size  content
//   0       4     "HLPK"
//   4       2     format, currently 1
//   6       2     header length, currently 48
//   8       4     payload length
//   12      32    SHA-256 of the payload
//   44      4     reserved (zero)
//   48      ...   UTF-8 manifest
//
// Manifest is one key=value per line:
//
//   id=hello.world
//   title=Hello
//   version=1
//   kind=detail          (detail or notice)
//   line=First line
//   line=Second line
//
// Declarative plugins are compiled out on the 4 MB profile; that partition
// table has no FATFS partition to install them on.
// ==========================================================

#if HL_ENABLE_PLUGINS

const int HL_PLUGIN_MAX          = 8;    // installed plugins kept at once
const int HL_PLUGIN_LINES        = 16;   // text lines per plugin
const int HL_PLUGIN_LINE_LEN     = 40;   // including terminator
const int HL_PLUGIN_ID_LEN       = 24;
const int HL_PLUGIN_TITLE_LEN    = 20;
const int HL_PLUGIN_PACKAGE_MAX  = 4096; // payload bytes
const int HL_PLUGIN_HEADER_LEN   = 48;

enum {
  HL_PLUGIN_KIND_DETAIL = 0,
  HL_PLUGIN_KIND_NOTICE = 1
};

struct hl_plugin_t {
  char     id[HL_PLUGIN_ID_LEN];
  char     title[HL_PLUGIN_TITLE_LEN];
  uint16_t version;
  uint8_t  kind;
  uint8_t  lineCount;
  char     lines[HL_PLUGIN_LINES][HL_PLUGIN_LINE_LEN];
};

// Mounts FATFS and scans /plugins. Safe to call once at setup; returns false
// when the partition cannot be mounted and leaves the registry on built-ins.
bool hlPluginsInit();

// Re-reads the directory and rebuilds the app descriptors. Called at boot and
// after an install/remove.
bool hlPluginsReload();

bool hlPluginsReady();
const char* hlPluginStatus();   // short text for the manage page
int  hlPluginCount();
const hl_plugin_t* hlPluginAt(int index);
const hl_plugin_t* hlPluginFind(const char* id);

// Validates, hashes and installs a package that is already on FATFS. On
// success the temp file is renamed to /plugins/<id>.hlp and the plugin list
// is reloaded. error is filled with a short reason on failure.
bool hlPluginInstall(const char* path, char* error, int errorLen);

// App descriptors handed to hl_registry.cpp. One generic app per plugin,
// built from the manifest in RAM.
int  hlPluginAppCount();
const hl_app_t* hlPluginAppAt(int index);

#endif  // HL_ENABLE_PLUGINS

#endif  // HL_PLUGIN_H
