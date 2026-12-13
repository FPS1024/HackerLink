#ifndef HL_PLUGIN_SERVER_H
#define HL_PLUGIN_SERVER_H

#if HL_ENABLE_PLUGINS

// ==========================================================
// Plugin install server.
//
// The same transport as OTA: the board raises its own access point and serves
// a tiny page on PLUGIN_PORT (8081). A phone or laptop uploads a .hlp package;
// the device verifies the header and SHA-256, installs it atomically and
// reloads the plugin list. Nothing runs in the background: leaving the page
// stops the server and drops the access point.
// ==========================================================

void pluginServerEnter();
void pluginServerLeave();
void pluginServerPoll();

bool pluginServerRunning();
int  pluginServerClients();
const char* pluginServerUrl();
const char* pluginServerStatus();

#endif  // HL_ENABLE_PLUGINS

#endif  // HL_PLUGIN_SERVER_H
