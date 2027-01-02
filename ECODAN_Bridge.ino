/*
    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// -- Supported Hardware -- //
/* DEPRECATED (1 Jan 2027): Witty ESP8266    / Core 3.1.2 / Flash 4MB (1MB FS / 1MB OTA - 16KB Cache/48KB IRAM not shared) */
/* ESP32 AtomS3 Lite (ESP32S3 Dev Module)    / Core 3.1.1 / Flash 8M with SPIFFS (3MB APP / 1.5MB SPIFFS)                  */
/* ESP32 Ethernet WT32-ETH01                 / Core 3.1.1 / Flash 4MB (1.9MB APP / 180KB SPIFFS)                           */

#define LANG_EN


#if defined(ESP8266) || defined(ESP32)

// ==========================================
// FILE SYSTEM & CORE LIBRARIES
// ==========================================
#include <FS.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFiManager.h>
#include <ESPTelnet.h>

// ==========================================
// ESP8266 SPECIFIC
// ==========================================
#ifdef ESP8266
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <ESP8266WebServer.h>
#include <SoftwareSerial.h>
#include <sys/time.h>
#endif

// ==========================================
// ESP32 SPECIFIC (AtomS3 & WT32 Ethernet)
// ==========================================
#ifdef ESP32
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <HTTPUpdate.h>
#include <WiFiClientSecure.h>
#include "HttpsOTAUpdate.h"
#include <esp_wifi.h>
#include <esp_partition.h>
#include <esp_ota_ops.h>

#ifdef ARDUINO_WT32_ETH01
#include <Arduino.h>
#include <ETH.h>
#endif

// ==========================================
// ASYNC WEB SERVER (Excluded for WT32)
// ==========================================
#ifndef ARDUINO_WT32_ETH01
// If ESPAsyncWebServer conflicts with WebServer.h on your setup,
// ensure your libraries are updated rather than using macro hacks.
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#endif
#endif

// ==========================================
// LOCAL PROJECT HEADERS
// ==========================================
#include "Ecodan.h"
#include "AC.h"
#include "Melcloud.h"



#endif  // ESP8266 || ESP32

String FirmwareVersion = "7.2.0";
String LatestFirmwareVersion;

// Language for OTA Check
#if defined(LANG_FR)
String Language = "_FR";
#elif defined(LANG_EN)
String Language = "_EN";
#elif defined(LANG_DE)
String Language = "_DE";
#elif defined(LANG_NL)
String Language = "_NL";
#elif defined(LANG_ES)
String Language = "_ES";
#elif defined(LANG_IT)
String Language = "_IT";
#elif defined(LANG_FI)
String Language = "_FI";
#elif defined(LANG_SE)
String Language = "_SE";
#elif defined(LANG_PL)
String Language = "_PL";
#else
String Language = "_EN";
#endif


bool update_in_progress = false;
bool OTARestartPending = false;      // Firmware downloaded, waiting for RestartAllowed()
unsigned long OTARestartMillis = 0;  // When the download finished
String update_summary = "";

#ifdef ARDUINO_M5STACK_ATOMS3
String OTADeviceType = "Gen2";
#endif
#ifdef ARDUINO_WT32_ETH01
String OTADeviceType = "Ethernet";
#endif

#ifdef ESP8266  // Define the Witty ESP8266 Serial Pins
#define HEATPUMP_STREAM SwSerial1
#define MEL_STREAM SwSerial2
#define SERIAL_CONFIG SWSERIAL_8E1
int LDR = A0;
#define FTCCable_TxPin 16
#define FTCCable_RxPin 14
#define MEL_TxPin 1
#define MEL_RxPin 3
int Activity_LED = 2;
int Reset_Button = 4;
int Green_RGB_LED = 12;
int Blue_RGB_LED = 13;
int Red_RGB_LED = 15;
#endif

#ifdef ESP32  // Define the M5Stack Serial Pins
#define HEATPUMP_STREAM Serial1
#define MEL_STREAM Serial2
#define SERIAL_CONFIG SERIAL_8E1

#ifdef ARDUINO_M5STACK_ATOMS3
#include <LiteLED.h>
#define LED_TYPE LED_STRIP_WS2812
#define LED_TYPE_IS_RGBW 0
int LED_GPIO = 35;
#define LED_BRIGHT 100
static const crgb_t L_RED = 0xff0000;
static const crgb_t L_GREEN = 0x00ff00;
static const crgb_t L_BLUE = 0x0000ff;
static const crgb_t L_ORANGE = 0xffa500;
LiteLED myLED(LED_TYPE, LED_TYPE_IS_RGBW);
int Reset_Button = 41;
#define FTCCable_RxPin 2
#define FTCCable_TxPin 1
#define FTCProxy_RxPin 38
#define FTCProxy_TxPin 39
#define MEL_RxPin 8
#define MEL_TxPin 7
#endif

#ifdef ARDUINO_WT32_ETH01
#define FTCCable_RxPin 4
#define FTCCable_TxPin 2
#define MEL_RxPin 14
#define MEL_TxPin 12
#ifndef ETH_PHY_TYPE
#define ETH_PHY_TYPE ETH_PHY_LAN8720
#define ETH_PHY_ADDR 0
#define ETH_PHY_MDC 23
#define ETH_PHY_MDIO 18
#define ETH_PHY_POWER -1
#define ETH_CLK_MODE ETH_CLOCK_GPIO0_IN
#endif
#endif
#endif


#define Heartbeat_Range 99  // Heatbeat Max value
int Heart_Value = 0;        // Heatbeat ID

unsigned long SERIAL_BAUD = 2400;
bool shouldSaveConfig = false;
const int deviceId_max_length = 16;  // Maximum characters plus the terminating null (here and below)
const int hostname_max_length = 201;
const int port_max_length = 11;
const int user_max_length = 31;
const int password_max_length = 51;
const int basetopic_max_length = 31;
const int webpass_min_length = 4;   // Web interface password (set from Home Assistant): minimum characters
const int webpass_max_length = 33;  // 32 characters plus the terminating null
bool ShortCycleProtectionActive = false;
bool FlowFollowingActive = false;
bool DHWFlowFollowingActive = false;
bool MELCloud_Adapter_Connected = false;
float Z1_CurveFSP = 30;
float Z2_CurveFSP = 30;
float FlowTemp_Last = 0;
float FlowTemp_Target = 0;
int Flow_Inc_Count = 0;
const unsigned long PostDHW_Window_ms = 900000;  // Post DHW flow letdown safety cap (15min). The normal exit is much earlier, as soon as the Comp Curve is reachable
const float PostDHW_Descent_Offset = 0.5;        // During the letdown the flow setpoint is held this far BELOW the actual flow temperature (C), and it is also the hand-back point:
                                                 // the Comp Curve takes over as soon as flow - curve <= this. The FTC stops when flow > setpoint + 2.0C and flow reads in 0.5C steps,
                                                 // so 1.0 leaves one full 0.5C step either side (logged data: ~0.7 FTC step-ups/h at +1.0C vs ~1.1/h at +0.5C)
const float DHW_Follow_Min_Change = 0.5;         // DHW flow following rewrites the Zone 1 FSP only once the flow has moved this far from the value it last wrote (flow reads in 0.5C steps).
                                                 // Every write pauses the FTC reads (writes + 10s), and a full read cycle is 55 x 400ms = 22s: writing every 30s left ~16s per window,
                                                 // so the read cycle never completed during Hot Water. 1.0 halves the writes again, but the FSP can then lag the flow by up to 1.0C at the hand back

// -- Floor-aware Anti-Stop Flow Following (7.1.3) -- //
const float FOLLOW_MARGIN = 0.7;                      // Following holds FSP this far below the measured flow. Logged (Dec 2026, curve drops aside): 1 stop in 244h with the flow under 0.95C above FSP, 0.34/h at 1.0C
const float FOLLOW_STEP_UP_ERR = 1.2;                 // Follow up once flow - FSP reaches this: one 0.5C sensor step above FOLLOW_MARGIN (logged: 1.3 stops/h at 1.5C, and always above 2.0C)
const float FOLLOW_FAST_LEAD = 3.0;                   // On a fast flow rise the FSP goes this far ABOVE the flow, limited by the ceiling (#91)
const float FOLLOW_STEP_DOWN_ERR = 0.2;               // Follow down once flow - FSP falls to this, one sensor step below FOLLOW_MARGIN, before it reaches 0 (logged: ~30+ step-ups/h with flow at or below FSP)
const int FLOOR_BUCKETS = 41;                         // 1C outdoor buckets, -20C .. +20C (clamped at the ends)
const int FLOOR_MIN_VALID_HZ = 10;                    // Lowest frequency accepted as a floor. Some compressors reduce to 16Hz, so nothing above this is assumed
const unsigned long FLOOR_LEARN_RUN_S = 900;          // Ignore the first 15 min of a run (16Hz > 20Hz > floor start ramp, cold start ramp up)
const unsigned long FLOOR_LEARN_HOLD_MS = 300000;     // A frequency must be held 5 min to count
const unsigned long FLOOR_SAVE_INTERVAL_MS = 600000;  // Write the learned table at most every 10 min (it only changes when a lower floor is seen)
const char FloorTableFile[] = "/floorhz.bin";
uint8_t FloorHz[FLOOR_BUCKETS] = { 0 };  // Lowest held heating frequency per bucket, 0 = not learned. Only ever lowered (991 clears)
bool FloorTableDirty = false;
unsigned long FloorTableSavedMs = 0;
bool AtFloorNow = false;     // Compressor at or below the learned floor for the current outdoor temperature
int FloorHzNow = 0;          // Learned floor for the current outdoor temperature, 0 = unknown
bool FloorRunEnded = false;  // Room satisfied during a floor run: stop following until the next compressor start
float FollowOffset = 0;      // Current Zone 1 FSP offset above the curve / user target, from flow following (C)
uint8_t FollowLowReads = 0;  // Consecutive reads at or below FOLLOW_STEP_DOWN_ERR (persistence before a downward write)

// -- Curve Letdown -- //
// Used when the Zone 1 Comp Curve drops (end of a boost, setback, room influence) while the flow is still warm. Nothing here is a flow temperature, frequency, outdoor
// temperature or time to cool: those differ with unit size, emitters and water volume. Only the FTC's +2.0C rule, the 0.5C sensor step and the measured flow are used.
const float LETDOWN_GAP = 0.7;                        // The FSP is held this far below the highest recent flow, as FOLLOW_MARGIN. Logged: the compressor slows most at 0.45 - 0.95C, a larger gap only adds stops
const float LETDOWN_GAP_LOW = 0.5;                    // Used instead until the next reboot if this unit has stopped twice straight after a letdown write
const float LETDOWN_MIN_DROP = 0.5;                   // Smaller curve changes (normal weather drift) are written straight away, as before
const unsigned long LETDOWN_STALL_MS = 1200000;       // Hand over to normal following after 20 min without the flow falling another 0.5C (compressor at its minimum)
const unsigned long LETDOWN_MAX_MS = 3600000;         // ...or after 60 min in total
const unsigned long LETDOWN_STOP_WINDOW_MS = 90000;   // An outdoor unit stop this soon after a letdown write counts against LETDOWN_GAP
bool CurveLetdownActive = false;
float LetdownGapNow = LETDOWN_GAP;  // Drops to LETDOWN_GAP_LOW until the next reboot if this unit has stopped twice straight after a letdown write
uint8_t LetdownStops = 0;
float LetdownStartFSP = 0;             // FSP when the letdown started: the overshoot cap is counted from here until it ends
float LetdownLowest = 0;               // Lowest "highest recent flow" so far, to measure progress
unsigned long LetdownStartMs = 0;
unsigned long LetdownProgressMs = 0;
unsigned long LetdownWriteMs = 0;
float FlowHighNow = 0;                 // Highest flow in the current / previous 90s, so a flow reading flickering between two 0.5C steps does not cause writes
float FlowHighPrev = 0;
unsigned long FlowHighMs = 0;

int lastResetDay = -1;
const int OAT_Window_Size = 300;
float OAT_readings[OAT_Window_Size];
int OAT_readIndex = 0;
float OAT_total = 0;
float OAT_average = 0;
bool OAT_isFull = false;
bool inDefrostWindow = false;
bool A2APrevConnectedLastLoop = false;
bool A2WPrevConnectedLastLoop = false;
int Connection_attempt_counter = 0;
const uint32_t HP_RECONNECT_GRACE_MS = 30000;     // Silence required before the link counts as lost (Connected is briefly false at each 30s trigger / after writes)
const uint32_t HP_RECONNECT_INTERVAL_MS = 10000;  // Gap between recovery attempts
uint32_t HP_LinkLostMs = 0;
uint32_t HP_ReconnectLastMs = 0;
bool Reset_Button_pressed_at_boot = false;
bool SCMRestorePending = false;    // Saved Server Control Mode still to be restored this boot (needs MQTT connected)
bool ButtonRebootPending = false;  // Button exit requested, waiting for the heat pump write + config save before rebooting
bool ButtonFactoryReset = false;   // Button was held 10s+, wipe WiFi + file system once the exit has been written
unsigned long ButtonRebootStartMillis = 0;

// -- Server Control Mode Failsafe (GitHub issue #83, discussion #86) -- //
// The FTC holds Server Control Mode and the prohibits itself, so a Home Assistant, broker or network outage would otherwise leave them in place indefinitely.
// Once neither MQTT broker has been connected for SCM_FAILSAFE_MS, the bridge leaves Server Control Mode and the FTC goes back to its own schedules.
const unsigned long SCM_FAILSAFE_MS = 300000;         // 5 min with neither broker connected
const unsigned long SCM_FAILSAFE_RETRY_MS = 60000;    // Gap between exit attempts while the FTC still reports Server Control Mode (a write can fail to latch)
const uint8_t SCM_FAILSAFE_MAX_ATTEMPTS = 3;          // Per outage, so the bridge never keeps fighting something else that sets Server Control Mode
unsigned long MQTTLastConnectedMillis = 0;            // Last loop pass with a broker connected (0 = boot, so a broker that never connects also counts)
unsigned long SCMFailsafeAttemptMillis = 0;
uint8_t SCMFailsafeAttempts = 0;                      // Exit attempts in this outage, cleared when a broker is connected again
bool SCMFailsafeTripped = false;                      // Published as SCMFailsafe in the status report, until Server Control Mode is next set over MQTT (RAM only)

#ifdef ESP32  // Define the M5Stack AtomS3
const char* ISGR_root_ca =
  "-----BEGIN CERTIFICATE-----\n"
  "MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw\n"
  "TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh\n"
  "cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4\n"
  "WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu\n"
  "ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY\n"
  "MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc\n"
  "h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+\n"
  "0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U\n"
  "A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW\n"
  "T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH\n"
  "B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC\n"
  "B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv\n"
  "KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn\n"
  "OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn\n"
  "jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw\n"
  "qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI\n"
  "rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV\n"
  "HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq\n"
  "hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL\n"
  "ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ\n"
  "3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK\n"
  "NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5\n"
  "ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur\n"
  "TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC\n"
  "jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc\n"
  "oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq\n"
  "4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA\n"
  "mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d\n"
  "emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=\n"
  "-----END CERTIFICATE-----\n";

static HttpsOTAStatus_t otastatus;
#endif


// The extra parameters to be configured (can be either global or just in the setup)
// After connecting, parameter.getValue() will get you the configured value
// id/name placeholder/prompt default length
// Here you can pre-set the settings for the MQTT connection. The settings can later be changed via Wifi Manager.
struct MqttSettings {
  // These are the placeholder objects for the custom fields
  char deviceId[deviceId_max_length] = "000000000000";
  char wm_device_id_identifier[10] = "device_id";

  // Client 1
  char hostname[hostname_max_length] = "homeassistant.local";
  char user[user_max_length] = "Username";
  char password[password_max_length] = "Password";
  char port[port_max_length] = "1883";
  char baseTopic[basetopic_max_length] = "ASHP";
  char wm_mqtt_hostname_identifier[14] = "mqtt_hostname";
  char wm_mqtt_user_identifier[10] = "mqtt_user";
  char wm_mqtt_password_identifier[14] = "mqtt_password";
  char wm_mqtt_port_identifier[10] = "mqtt_port";
  char wm_mqtt_basetopic_identifier[15] = "mqtt_basetopic";

  // Client 2
  char hostname2[hostname_max_length] = "IPorDNS";
  char user2[user_max_length] = "Username";
  char password2[password_max_length] = "Password";
  char port2[port_max_length] = "1883";
  char baseTopic2[basetopic_max_length] = "ASHP";
  char wm_mqtt2_hostname_identifier[15] = "mqtt2_hostname";
  char wm_mqtt2_user_identifier[11] = "mqtt2_user";
  char wm_mqtt2_password_identifier[15] = "mqtt2_password";
  char wm_mqtt2_port_identifier[11] = "mqtt2_port";
  char wm_mqtt2_basetopic_identifier[16] = "mqtt2_basetopic";
};

struct UnitSettings {
  float UnitSize = 8.5;
  float GlycolStrength = 4.18;
  char unitsize_identifier[9] = "unitsize";
  char glycol_identifier[7] = "glycol";
  char compcurve_identifier[10] = "compcurve";
  char act_ctrl_sc_identifier[9] = "shortcyc";
  char mel_block_identifier[10] = "melblock";
  char remote_ac_identifier[10] = "ac_rmt";
  char webpass_identifier[8] = "webpass";
  char WebPassword[webpass_max_length] = "";  // Web interface password set from Home Assistant, empty = disabled
  char webauth_identifier[8] = "webauth";
#ifdef ARDUINO_WT32_ETH01
  // Ethernet has no access point, so there is no first-time setup window where the device ID can be discovered.
  // Stay open until a password is set from the Home Assistant "Web Interface Password" entity (which turns the login on).
  bool WebAuthEnabled = false;
#else
  bool WebAuthEnabled = true;  // False = login disabled (an empty password was sent from Home Assistant)
#endif
  String CompCurve = "{\"base\":{\"zone1\":{\"curve\":[{\"flow\":60,\"outside\":-10},{\"flow\":35,\"outside\":0},{\"flow\":20,\"outside\":15},{\"flow\":10,\"outside\":20}]},\"zone2\":{\"curve\":[{\"flow\":60,\"outside\":-10},{\"flow\":35,\"outside\":0},{\"flow\":20,\"outside\":15}]}},\"zone1\":{\"active\":false,\"manual_offset\":0,\"temp_offset\": 0,\"wind_offset\":0},\"zone2\":{\"active\":false,\"manual_offset\":0,\"temp_offset\": 0,\"wind_offset\":0},\"use_local_outdoor\":true,\"max_flow_overshoot\": 3,\"floor_allowance\": 0,\"room_stop_hyst\": 0.5,\"fixedlockoutduration\": 0}";
  float z1_manual_offset = 0;
  float z1_wind_offset = 0;
  float z1_temp_offset = 0;
  float z2_manual_offset = 0;
  float z2_wind_offset = 0;
  float z2_temp_offset = 0;
  float cloud_outdoor = 0;
  bool cloud_outdoor_valid = false;  // RAM only: a cloud outdoor temperature has been received since boot (0C is a valid reading, so the value alone cannot tell)
  bool use_local_outdoor = true;
  bool z1_active = false;
  bool z2_active = false;
  bool shortcycleprotectionenabled = false;
  bool BlockWriteFromMELCloud = false;
  float max_flow_overshoot = 3;
  float floor_allowance = 0;       // C above the curve the FSP may follow WHILE AT THE FLOOR FREQUENCY. Only used when > max_flow_overshoot. 0 = off
  float room_stop_hyst = 0.5;      // C above the room setpoint that ends a floor-allowance run (needs a room temperature and setpoint)
  float fixedlockoutduration = 0;  // 0 = auto
  bool z1_room_influence_active = false;
  bool z2_room_influence_active = false;
  bool z1_use_local_sensor = false;
  bool z2_use_local_sensor = false;
  float z1_room_setpoint = 0;
  float z1_room_temperature = 0;
  float z2_room_setpoint = 0;
  float z2_room_temperature = 0;
  bool RemoteTempOn = false;
  float ac_remote_room_temp = 0;
  bool ac_remote_val_change = false;
  // Server Control Mode (SCM) on/off, saved to config.json when entered or exited and restored after a reboot once MQTT has connected
  // (the prohibit states are held by the FTC, so only the on/off state is stored)
  char scm_identifier[4] = "scm";
  bool scm_active = false;
};

#ifdef ESP32
HTTPClient http;
WiFiClientSecure NetworkClient;  // Encryption Support
#endif

MqttSettings mqttSettings;
UnitSettings unitSettings;
ECODAN HeatPump;
MELCLOUD MELCloud;
AC AC;
#ifdef ESP8266
SoftwareSerial SwSerial1;
SoftwareSerial SwSerial2;
#endif
WiFiClient NetworkClient1;
WiFiClient NetworkClient2;
PubSubClient MQTTClient1(NetworkClient1);
PubSubClient MQTTClient2(NetworkClient2);
ESPTelnet TelnetServer;

// Delcare Global Scope for Non-Blocking, always active Portal with "TEMP" placeholder, real values populated later from filesystem
WiFiManagerParameter custom_mqtt_server("server", "<b>Required</b> Primary MQTT Server (IP Address or DNS)", "TEMP", hostname_max_length - 1);
WiFiManagerParameter custom_mqtt_user("user", "Primary MQTT Username", "TEMP", user_max_length - 1);
WiFiManagerParameter custom_mqtt_pass("pass", "Primary MQTT Password", "TEMP", password_max_length - 1);
WiFiManagerParameter custom_mqtt_port("port", "Primary MQTT Server Port (Default: 1883)", "TEMP", port_max_length - 1);
WiFiManagerParameter custom_mqtt_basetopic("basetopic", "Primary MQTT Base Topic<br><font size='0.8em'>A unique topic name</font>", "TEMP", basetopic_max_length - 1);
WiFiManagerParameter custom_mqtt2_server("server2", "<hr><b>Optional</b> Secondary MQTT Server<br><font size='0.8em'>You can send data to a second MQTT broker, <b>leave default or blank if not in use</b></font>", "TEMP", hostname_max_length - 1);
WiFiManagerParameter custom_mqtt2_user("user2", "Secondary MQTT Username", "TEMP", user_max_length - 1);
WiFiManagerParameter custom_mqtt2_pass("pass2", "Secondary MQTT Password", "TEMP", password_max_length - 1);
WiFiManagerParameter custom_mqtt2_port("port2", "Secondary MQTT Server Port", "TEMP", port_max_length - 1);
WiFiManagerParameter custom_mqtt2_basetopic("basetopic2", "Secondary MQTT Base Topic", "TEMP", basetopic_max_length - 1);
WiFiManagerParameter custom_device_id("device_id", "<hr>Device ID<br><font size='0.8em'>Only modify if upgrading or changing hardware, copy your previous device ID over</font>", "TEMP", deviceId_max_length - 1);

WiFiManager wifiManager;

#include "TimerCallBack.h"
#include "Debug.h"
#include "MQTTDiscovery.h"

bool FileSystemMounted = false;  // False = settings can't be read or saved. Only /erase (or the 10s button hold) may format
void RebootBridge(void);         // Used by handleFullErase() in MQTTConfig.h
#include "MQTTConfig.h"


void HeatPumpQueryStateEngine(void);
void WriteStateEngine(void);
void MELCloudQueryReplyEngine(void);
void HeatPumpQuerySVCEngine(void);
void TriggerStateMachines(void);
void HandleReconnection(void);
void RebootBridge(void);
bool RestartAllowed(unsigned long OverdueFor);
bool BrokerConfigured(void);
void MQTTWatchdog(void);
void SaveSCMIntent(void);
void ExitShortCycleLockout(bool WriteToFTC);
void SaveDHWBoostState(void);
void RestoreDHWBoostState(void);
void RestoreServerControlMode(void);
void ExitServerControlMode(void);
void ServerControlModeFailsafe(void);
bool SCMFailsafeDue(void);
void SetZoneProhibit(uint8_t Index, uint8_t OnOff);
uint8_t ControlModeInDirection(uint8_t Mode, bool Cool);
void ZoneClimateMode(uint8_t Zone, const String& Request);
const char* SystemOperationModeText(void);
void Zone1Report(void);
void Zone2Report(void);
void HotWaterReport(void);
void SystemReport(void);
void AddServiceValue(JsonDocument& doc, const __FlashStringHelper* Key, uint8_t ServiceCode, int16_t Value);
void ConfigurationReport(void);
void AdvancedReport(void);
void AdvancedTwoReport(void);
void EnergyReport(void);
void StatusReport(void);
void CompCurveReport(void);
void ActiveControlReport(void);
void ACReport(void);
void CalculateCompCurve(void);
void FastPublish(void);
void dhw_flow_follower(void);
void post_dhw_flow_follower(void);
void ReleaseFlowFollowing(void);
void LearnFloor(void);
void HeatingFlowFollower(void);
bool HeatingFollowGate(void);
bool CurveLetdownNeeded(void);
void StartCurveLetdown(void);
void LoadFloorTable(void);
void SaveFloorTable(void);
int EffectiveFloorHz(float oat);
float ControlFlowTemperature(void);

#ifdef ESP32  // Define the M5Stack AtomS3
void CheckForOTAUpdates(void);
#endif

TimerCallBack HeatPumpQuery1(400, HeatPumpQueryStateEngine);  // Set to 400ms (Safe), 320-350ms best time between messages
TimerCallBack HeatPumpQuery2(30000, TriggerStateMachines);    // Set to 20-30s for heat pump query frequency
TimerCallBack HeatPumpQuery3(30000, handleMQTTState);         // Re-connect attempt timer if MQTT is not online
TimerCallBack HeatPumpQuery4(30000, handleMQTT2State);        // Re-connect attempt timer if MQTT Stream 2 is not online
TimerCallBack HeatPumpQuery5(1000, WriteStateEngine);         // Set to 1000ms (Safe), 320-350ms best time between messages
TimerCallBack HeatPumpQuery6(2000, FastPublish);              // Publish some reports at a faster rate
TimerCallBack HeatPumpQuery7(300000, CalculateCompCurve);     // Calculate the Compensation Curve based on latest data   //300000 = 5min

#ifdef ESP32                                                // Define the M5Stack AtomS3
TimerCallBack HeatPumpQuery8(7200000, CheckForOTAUpdates);  // Set check period to 1hr
#endif

TimerCallBack HeatPumpQuery9(30000, dhw_flow_follower);  // 30s DHW Flow Setpoint Follower

unsigned long looppreviousMicros = 0;              // variable for comparing millis counter
unsigned long ftcpreviousMillis = 0;               // variable for comparing millis counter
unsigned long wifipreviousMillis = 0;              // variable for comparing millis counter
unsigned long postwrpreviousMillis = 0;            // variable for comparing millis counter
unsigned long postdfpreviousMillis = 0;            // variable for comparing millis counter
unsigned long lockoutpreviousMillis = 0;           // variable for comparing millis counter
unsigned long lockoutdurationMillis = 0;           // variable for comparing millis counter
unsigned long compressorrundurationMillis = 0;     // variable for comparing millis counter
unsigned long postdhwfspdurationMillis = 0;        // variable for comparing millis counter
unsigned long lastConsumedEnergyTimestamp = 0;     // variable for comparing millis counter
unsigned long lastDeliveredEnergyTimestamp = 0;    // variable for comparing millis counter
const unsigned long ENERGY_MAX_SAMPLE_MS = 60000;  // Longest interval the energy meter will integrate over (SystemReport runs every 2s, 30s at worst)
unsigned long buttonPressStartTime = 0;            // variable for comparing millis counter
unsigned long lastBlinkTime = 0;                   // variable for comparing millis counter
unsigned long PortalRetryMillis = 0;               // Last STA retry while the config portal is open
unsigned long PortalNoClientMillis = 0;            // Last time the config portal AP had no device joined
#define PORTAL_CLIENT_GRACE 300000UL               // A device on the portal AP holds off the saved WiFi retry for this long, then retries carry on around it
#define MQTT_WIFI_RESET_FIRST 180000UL             // WiFi connected but no MQTT broker for 3 min: reconnect the WiFi (before the Server Control Mode failsafe acts at 5 min)
#define MQTT_WIFI_RESET_REPEAT 900000UL            // ...and every 15 min after that
#define MQTT_RESTART_AFTER 3600000UL               // Still no broker after 60 min: restart, once (only if a broker has been connected since boot)
#define RESTART_HOLD_MAX 7200000UL                 // Longest an automatic restart waits for a lockout, DHW boost or write to finish
bool buttonWasPressed = false;
bool ledState = false;
int FTCLoopSpeed, CPULoopSpeed;  // variable for holding loop time in ms
int CPULoopSpeedMax = 0;         // Longest loop pass since the last StatusReport (us). CPULoopSpeed is only the pass before the report
uint16_t SvcRequested = 0;
int16_t SvcReply = 0;
bool WiFiOneShot = true;
bool CableConnected = true;
bool WiFiConnectedLastLoop = false;
bool PostWriteTrigger = false;
bool PostDHWTimer = false;
bool DHWFollowedThisRun = false;  // Latched when DHW flow following ran in this Hot Water run, consumed when the post DHW letdown starts
bool CompressorRunningLastLoop = false;
bool shortcycleprotectionexit = false;
int ShortCycleCauseNumber = 0;
uint8_t shortcycleprotection_svc_pre[6] = { 0, 0, 0, 0, 0, 0 };  // Format: SCM, DHW, Z1H, Z1C, Z2H, Z2C
uint8_t dhw_svc_pre[6] = { 0, 0, 0, 0, 0, 0 };                   // Format: SCM, DHW, Z1H, Z1C, Z2H, Z2C
unsigned long CompressorStopStartTimer[2] = { 0, 0 };            // Compressor Last Stop Time, Compressor Last Start Time
unsigned long CompressorPeriodDurations[2] = { 0, 0 };           // Last 2 Compressor Periods
bool CompressorPeriodsChanged = false;                           // Set when a new compressor period is recorded (or Short Cycle Protection is switched on), so each pair of periods is only evaluated once

extern int cmd_queue_length;
extern int cmd_queue_position;
extern int ac_cmd_queue_length;
extern int ac_cmd_queue_position;
extern bool WriteInProgress;
extern bool ACWriteInProgress;
extern int CurrentWriteAttempt;
extern int ACCurrentWriteAttempt;
byte NormalHWBoostOperating = 0;
uint8_t FTCVersionLastLoop = 0;
uint8_t ACC9LastLoop = 0;
bool ACHeatLowRangeLastLoop = false;  // A2A Heat mode (10C setpoint minimum) at the last loop
uint8_t FrequencyLastLoop = 0;
uint8_t SysOpModeLastLoop = 0;  // System Operation Mode at the previous loop pass (edge detection for the end of a DHW run)
double cumulativeEnergyToday[6] = { 0, 0, 0, 0, 0, 0 };      // Format: Heating Consumed, Cooling Consumed, DHW Consumed, Heating Delivered, Cooling Delivered, DHW Delivered
double cumulativeEnergyYesterday[6] = { 0, 0, 0, 0, 0, 0 };  // Format: Heating Consumed, Cooling Consumed, DHW Consumed, Heating Delivered, Cooling Delivered, DHW Delivered

#ifdef ARDUINO_WT32_ETH01
static bool eth_connected = false;
#endif

#if defined(ESP32) && !defined(ARDUINO_WT32_ETH01)
#define ROAM_CHECK_INTERVAL 300000UL  // Check every 5 min
#define ROAM_FIRST_CHECK 20000UL      // First check 20 s after each (re)connection
#define ROAM_WEAK_RSSI -70            // Above this the signal is good enough, no scan
#define ROAM_MIN_GAIN 8               // Minimum gain (dB) to change AP
#define ROAM_UNLOCK_AFTER 30000UL     // Chosen AP unreachable for 30 s: accept any AP
#define ROAM_CLEAR_LOCK_EVERY 2000UL  // Connected with the AP lock still saved: interval between attempts to clear it
unsigned long RoamLastCheck = 0;
unsigned long RoamLockMillis = 0;  // Last roam, unlock or lock clearing attempt
bool RoamScanRunning = false;
bool RoamBssidLocked = false;
unsigned long RoamCount = 0;  // Number of WiFi reconnection attempts launched by the roam code (AP change + unlock)
String RoamSSID = "";
String RoamPSK = "";
#endif



#if defined(ESP32) && !defined(ARDUINO_WT32_ETH01)
bool ClearSavedAPLock(void);
#endif

void setup() {
  LatestFirmwareVersion = FirmwareVersion;

  WiFi.mode(WIFI_STA);         // explicitly set mode, esp defaults to STA+AP
#if defined(ESP32) && !defined(ARDUINO_WT32_ETH01)
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);  // Join the strongest AP with the network name, not the first one found
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  ClearSavedAPLock();  // A restart with a roam lock saved would otherwise only ever try that one AP
#endif

  HEATPUMP_STREAM.begin(SERIAL_BAUD, SERIAL_CONFIG, FTCCable_RxPin, FTCCable_TxPin);  // Rx, Tx
  HeatPump.SetStream(&HEATPUMP_STREAM);
  AC.SetStream(&HEATPUMP_STREAM);
  MEL_STREAM.begin(SERIAL_BAUD, SERIAL_CONFIG, MEL_RxPin, MEL_TxPin);  // Rx, Tx
  MELCloud.SetStream(&MEL_STREAM);

#ifdef ARDUINO_WT32_ETH01
  // For stability, toggle the Oscillator Clock Synchronization pin
  // 1. Allow 5V rail, 3.3V LDO, and 50MHz crystal to fully stabilize
  delay(250);

  // 2. Drive PHY Hardware Reset (GPIO16) LOW
  pinMode(16, OUTPUT);
  digitalWrite(16, LOW);
  delay(50);  // Holding reset for 50ms ensures PHY internal state clear

  // 3. Drive PHY Hardware Reset (GPIO16) HIGH
  digitalWrite(16, HIGH);
  delay(100);  // Allow PHY MDIO/MDC registers & PLL to lock post-reset

  Network.onEvent(onEvent);
  ETH.begin();
#endif

#if defined(ESP32) && !defined(ARDUINO_WT32_ETH01)
  pinMode(Reset_Button, INPUT);  // Pushbutton on other modules

  if (digitalRead(Reset_Button) == LOW) {  // Inverted (Button Pushed is LOW at boot)
    LED_GPIO = 42;                         // Change for Asgard Firmware
    Reset_Button_pressed_at_boot = true;   // Ignoring push button state after boot
  }
#endif


// -- Lights for ESP8266 and ESP32 -- //
#ifdef ARDUINO_M5STACK_ATOMS3    // Define the M5Stack LED
  myLED.begin(LED_GPIO, 1);      // initialze the myLED object. Here we have 1 LED attached to the LED_GPIO pin
  myLED.brightness(LED_BRIGHT);  // set the LED photon intensity level
#endif
#ifdef ESP8266                     // Define the Witty ESP8266 Ports
  pinMode(Activity_LED, OUTPUT);   // ESP8266 Onboard LED
  pinMode(LDR, INPUT);             // LDR
  pinMode(Red_RGB_LED, OUTPUT);    // Red (RGB) LED
  pinMode(Green_RGB_LED, OUTPUT);  // Green (RGB) LED
  pinMode(Blue_RGB_LED, OUTPUT);   // Blue (RGB) LED

  digitalWrite(Activity_LED, HIGH);  // Set On (Inverted)
  digitalWrite(Red_RGB_LED, LOW);    // Set Off
  digitalWrite(Green_RGB_LED, LOW);  // Set Off
  digitalWrite(Blue_RGB_LED, LOW);   // Set Off
#endif

  readSettingsFromConfig();
  LoadFloorTable();                             // Learned compressor floor frequencies (file system is mounted by readSettingsFromConfig)
  SCMRestorePending = unitSettings.scm_active;  // Restore Server Control Mode once MQTT has connected
  initializeWifiManager();
  if (shouldSaveConfig) {
    saveConfig();
  }
  setupTelnet();
  startTelnet();  // Enable for Debugging Messages

  MQTTClient1.setBufferSize(2048);  // Increase MQTT Buffer Size
  MQTTClient2.setBufferSize(2048);  // Increase MQTT Buffer Size

  RecalculateMQTTTopics();
  RecalculateMQTT2Topics();

  initializeMQTTClient1();
  MQTTClient1.setCallback(MQTTonData);

  initializeMQTTClient2();
  MQTTClient2.setCallback(MQTTonData);

  // First broker connection attempts. From here on handleMQTTState / handleMQTT2State retry every 30s, and the read, write and trigger paths only
  // check connected(): MQTTReconnect() is a blocking connect, and to a broker that is down (e.g. no Home Assistant) it stalls the loop on every call
  MQTTReconnect();
  MQTT2Reconnect();

  ApplyWebPortalAuth();  // Password from Home Assistant (config.json), otherwise the device ID, or no login if it was disabled
  wifiManager.startWebPortal();

  MDNS.begin("heatpump");
  MDNS.addService("http", "tcp", 80);
#ifdef ESP32
  HttpsOTA.onHttpEvent(HttpEvent);
#endif

  // Reset HeatPump flags
  HeatPump.Status.Write_To_Ecodan_OK = HeatPump.Status.HasAnsweredDips = false;

  // Reset AC flags
  AC.Status.Write_To_Ecodan_OK = AC.Status.tempMode = AC.Status.RmtempMode =
    AC.Status.C9 = AC.Status.CD = AC.Status.CE = HeatPump.PrevConnected = AC.PrevConnected = false;
  AC.Status.SupportsHozVane = true;

#ifdef ESP32
  if (WiFi.status() == WL_CONNECTED) { CheckForOTAUpdates(); }
#endif

  //CalculateCompCurve();
  for (int i = 0; i < OAT_Window_Size; i++) { OAT_readings[i] = 0; }
}


void loop() {
  // -- Loop Start -- //
  looppreviousMicros = micros();  // Loop Speed Check

  // -- Process Handlers -- //
  HeatPumpQuery1.Process();
  HeatPumpQuery2.Process();
  HeatPumpQuery3.Process();
  HeatPumpQuery4.Process();
  HeatPumpQuery5.Process();
  HeatPumpQuery6.Process();
  HeatPumpQuery7.Process();
#ifdef ESP32
  HeatPumpQuery8.Process();
#endif
  HeatPumpQuery9.Process();

  // -- Heat Pump Connection Handler -- //
  const bool HPLinkUp = HeatPump.HeatPumpConnected() || AC.HeatPumpConnected();
  const bool HPTypeKnown = HeatPump.PrevConnected || AC.PrevConnected;  // A2W or A2A seen at least once since boot

  if (HPLinkUp) {
    Connection_attempt_counter = 0;  // Reset the counter
    HP_LinkLostMs = 0;
  } else if (!HPTypeKnown) {
    HandleConnectionAttempts();  // Never connected yet: probe A2W/A2A (and cable/proxy)
  } else {
    if (HP_LinkLostMs == 0) { HP_LinkLostMs = millis(); }  // Was up before, start timing the silence
    if (millis() - HP_LinkLostMs >= HP_RECONNECT_GRACE_MS) { HandleReconnection(); }
  }

  MELCloudQueryReplyEngine();
  MQTTClient1.loop();
  MQTTClient2.loop();
  TelnetServer.loop();

  if (HeatPump.PrevConnected) {
    HeatPump.Process();
  } else if (AC.PrevConnected) {
    AC.Process();
  }

  MELCloud.Process();
  MELCloudQueryReplyEngine();  // Answer the adapter now, not after the rest of the loop: its handshake is time critical
  wifiManager.process();


#ifdef ESP32
  otastatus = HttpsOTA.status();
  // The library never clears its failed flag, so after one failed update it can't report a successful retry. A changed boot partition shows the new firmware is installed
  const bool OTAInstalled = update_in_progress && esp_ota_get_boot_partition() != esp_ota_get_running_partition();
  if (otastatus == HTTPS_OTA_SUCCESS || OTAInstalled || OTARestartPending) {
    if (!OTARestartPending) {
      OTARestartPending = true;
      OTARestartMillis = millis();
      update_in_progress = false;  // The download is finished, RestartAllowed() waits for it otherwise
      printCurrentTime();
      DEBUG_PRINTLN(F("Firmware updated successfully - Rebooting..."));
      update_summary = ShortCycleProtectionActive ? "Update Successful - Rebooting after Short Cycle Lockout" : "Update Successful - Rebooting";
      UpdateReport();  // Send MQTT Status out
    }
    if (RestartAllowed(millis() - OTARestartMillis)) {  // A lockout (or DHW boost) can start during the download, and its restore must reach the FTC first
      delay(1000);
      ESP.restart();
    }
  } else if (otastatus == HTTPS_OTA_FAIL && update_in_progress) {  // Once per attempt, the status stays at failed
    printCurrentTime();
    DEBUG_PRINTLN(F("Firmware Update Failed"));
    update_summary = "Update Failed";
    update_in_progress = false;
    UpdateReport();  // Send MQTT Status out
  }
#endif

  // -- Config Saver -- //
  if (shouldSaveConfig) {
    saveConfig();
    CalculateCompCurve();  // Reload the Comp Curve
  }                        // Handles WiFiManager Settings Changes

  // -- Heat Pump Write Command Handler -- //
  if (HeatPump.Status.Write_To_Ecodan_OK && WriteInProgress) {  // A write command is executing
    DEBUG_PRINTLN(F("Write OK!"));                              // Pause normal processsing until complete
    HeatPump.Status.Write_To_Ecodan_OK = false;                 // Set back to false
    WriteInProgress = false;                                    // Set back to false
    if (cmd_queue_length > cmd_queue_position) {                // If the queue has items
      cmd_queue_position++;                                     // Increment the position
      CurrentWriteAttempt = 0;                                  //
    } else {                                                    // All commands written, reset
      cmd_queue_position = 1;
      cmd_queue_length = 0;
      CurrentWriteAttempt = 0;
      PostWriteTrigger = true;  // Allows 10s to pass, then restarts read operation
      postwrpreviousMillis = millis();
    }  // Dequeue the last message that was written
    // Note: Re-publishes if SVC is successful
    // connected() only: MQTTReconnect() here ran a blocking connect after EVERY write when broker 1 was down, before broker 2 was even tried (handleMQTTState retries every 30s)
    if (MQTTClient1.connected() || MQTTClient2.connected()) { PublishAllReports(); }  // Publish update to the MQTT Topics
  } else if ((WriteInProgress) && (CurrentWriteAttempt > 10)) {                       // After 10 attempts to write
    if (cmd_queue_length > cmd_queue_position) {
      cmd_queue_position++;  // Skip this write + Increment the position
      CurrentWriteAttempt = 0;
    } else {
      cmd_queue_position = 1;  // All commands written, reset
      cmd_queue_length = 0;
      CurrentWriteAttempt = 0;
      WriteInProgress = false;  // Nothing is executing any more. Left set, it blocked every write gated on !WriteInProgress until some other write completed
      PostWriteTrigger = true;  // Allows 10s to pass, then restarts read operation
      postwrpreviousMillis = millis();
    }
  }
  if (AC.Status.Write_To_Ecodan_OK && ACWriteInProgress) {  // A write command is executing
    DEBUG_PRINTLN(F("Write OK!"));                          // Pause normal processsing until complete
    AC.Status.Write_To_Ecodan_OK = false;                   // Set back to false
    ACWriteInProgress = false;                              // Set back to false
    if (ac_cmd_queue_length > ac_cmd_queue_position) {      // If the queue has items
      ac_cmd_queue_position++;                              // Increment the position
      ACCurrentWriteAttempt = 0;                            //
    } else {                                                // All commands written, reset
      ac_cmd_queue_position = 1;
      ac_cmd_queue_length = 0;
      ACCurrentWriteAttempt = 0;
      PostWriteTrigger = true;  // Allows 10s to pass, then restarts read operation
      postwrpreviousMillis = millis();
    }                                                                    // Dequeue the last message that was written
    if (MQTTClient1.connected() || MQTTClient2.connected()) { PublishAllACReports(); }  // Publish update to the MQTT Topics (connected() only, as A2W above)
  } else if ((ACWriteInProgress) && (ACCurrentWriteAttempt > 10)) {                     // After 10 attempts to write
    if (ac_cmd_queue_length > ac_cmd_queue_position) {
      ac_cmd_queue_position++;  // Skip this write + Increment the position
      ACCurrentWriteAttempt = 0;
    } else {
      ac_cmd_queue_position = 1;  // All commands written, reset
      ac_cmd_queue_length = 0;
      ACCurrentWriteAttempt = 0;
      ACWriteInProgress = false;  // Nothing is executing any more (as A2W above)
      PostWriteTrigger = true;  // Allows 10s to pass, then restarts read operation
      postwrpreviousMillis = millis();
    }
  }


  // -- Read Operation Restart -- //
  if ((PostWriteTrigger) && (millis() - postwrpreviousMillis >= 10000)) {  // Allow 10s to pass before re-starting reads for FTC to process
    printCurrentTime();
    DEBUG_PRINTLN(F("Restarting Read Operations"));
    HeatPump.PauseStateMachine = false;
    AC.PauseStateMachine = false;
    PostWriteTrigger = false;
  }

  // -- Server Control Mode Restore (once MQTT is connected) -- //
  RestoreServerControlMode();

  // -- Server Control Mode Failsafe (no MQTT broker for 5 min) -- //
  // Before the WiFi Status Handler, so on the pass the 5 min WiFi restart is due the exit has already been queued and the restart waits for it
  ServerControlModeFailsafe();

  // -- Time Sync -- //
  if (HeatPump.Status.SyncTime) { syncCurrentTime(); }

  // -- WiFi Status Handler -- //
  if (WiFi.status() != WL_CONNECTED && !wifiManager.getConfigPortalActive()) {
    if (WiFiOneShot) {
      wifipreviousMillis = millis();
      WiFiOneShot = false;
#ifdef ESP8266                           // Define the Witty ESP8266 Ports
      digitalWrite(Blue_RGB_LED, LOW);   // Turn the Blue LED Off
      digitalWrite(Green_RGB_LED, LOW);  // Turn the Green LED Off
      digitalWrite(Red_RGB_LED, HIGH);   // Turn the Red LED On
#endif
#ifdef ARDUINO_M5STACK_ATOMS3  // Define the M5Stack LED
      myLED.setPixel(0, L_RED, 1);
#endif
    }  // Oneshot to start the timer
    if (millis() - wifipreviousMillis >= 300000 && RestartAllowed(millis() - wifipreviousMillis - 300000)) {
#ifdef ESP8266                          // Define the Witty ESP8266 Ports
      digitalWrite(Red_RGB_LED, HIGH);  // Flash the Red LED
      delay(500);
      digitalWrite(Red_RGB_LED, LOW);
      delay(500);
      digitalWrite(Red_RGB_LED, HIGH);
      delay(500);
      digitalWrite(Red_RGB_LED, LOW);
      delay(500);
      digitalWrite(Red_RGB_LED, HIGH);
      ESP.reset();
#endif
#ifdef ARDUINO_M5STACK_ATOMS3       // Define the M5Stack LED
      myLED.setPixel(0, L_RED, 1);  // set the LED colour and show it     // Flash the Red LED
      myLED.brightness(LED_BRIGHT, 1);
      delay(500);
      myLED.brightness(0, 1);
      delay(500);
      myLED.brightness(LED_BRIGHT, 1);
      delay(500);
      myLED.brightness(0, 1);
      delay(500);
      myLED.brightness(LED_BRIGHT, 1);
#endif
#if defined(ESP32) && !defined(ARDUINO_WT32_ETH01)
      ESP.restart();  // Every ESP32 WiFi board, not only the AtomS3
#endif
    }  // Wait for 5 mins to try reconnects then force restart
#if defined(ESP32) && !defined(ARDUINO_WT32_ETH01)
    WiFiRoamUnlock(millis() - wifipreviousMillis);  // Release the chosen AP if it has gone
#endif
    WiFiConnectedLastLoop = false;
  } else if (WiFi.status() != WL_CONNECTED && wifiManager.getConfigPortalActive()) {
#ifdef ESP8266                         // Define the Witty ESP8266 Ports
    digitalWrite(Blue_RGB_LED, HIGH);  // Turn the Blue LED On
    analogWrite(Green_RGB_LED, LOW);   // Green LED on, 25% brightness
    digitalWrite(Red_RGB_LED, LOW);    // Turn the Red LED Off
#endif
#ifdef ARDUINO_M5STACK_ATOMS3  // Define the M5Stack LED
    myLED.setPixel(0, L_BLUE, 1);
#endif
#if defined(ESP32) && !defined(ARDUINO_WT32_ETH01)
    // Saved WiFi: retry the saved network (any AP) every 60 s. A device on the portal AP holds this off for 5 min only: the portal AP is open, so a phone used
    // for the setup can join it by itself when the home WiFi drops, and used to block the retries (and the portal timeout) for as long as it stayed
    if (WiFi.softAPgetStationNum() == 0) { PortalNoClientMillis = millis(); }
    const unsigned long PortalClientFor = millis() - PortalNoClientMillis;
    if (wifiManager.getWiFiIsSaved() && (PortalClientFor == 0 || PortalClientFor >= PORTAL_CLIENT_GRACE) && millis() - PortalRetryMillis >= 60000UL) {
      PortalRetryMillis = millis();
      DEBUG_PRINTLN(F("Config portal active, retrying saved WiFi"));
      WiFi.begin();
    }
#endif
    WiFiConnectedLastLoop = false;
  } else {                              // WiFi is connected
    if (!WiFiConnectedLastLoop) {       // Used to update LEDs only on transition of state
#ifdef ESP8266                          // Define the Witty ESP8266 Ports
      digitalWrite(Blue_RGB_LED, LOW);  // Turn the Blue LED Off
      analogWrite(Green_RGB_LED, 30);   // Green LED on, 25% brightness
      digitalWrite(Red_RGB_LED, LOW);   // Turn the Red LED Off
#endif
#ifdef ARDUINO_M5STACK_ATOMS3  // Define the M5Stack LED
      myLED.setPixel(0, L_GREEN, 1);
#endif
    }
#if defined(ESP32) && !defined(ARDUINO_WT32_ETH01)
    WiFiRoamHandler(!WiFiConnectedLastLoop);    // Connect to a stronger mesh AP
    if (wifiManager.getConfigPortalActive()) {  // Connected while the boot config portal is still open
      DEBUG_PRINTLN(F("WiFi connected, closing config portal"));
      wifiManager.stopConfigPortal();  // Closes the portal AP, but also stops the web server
    }
    if (!wifiManager.getConfigPortalActive() && !wifiManager.getWebPortalActive()) {  // Web server stopped (portal closed or timed out): restart it
      DEBUG_PRINTLN(F("Starting Web Portal"));
      wifiManager.startWebPortal();
    }
#endif
    WiFiOneShot = true;
    WiFiConnectedLastLoop = true;
  }

  // -- MQTT Watchdog (WiFi connected, no broker) -- //
  MQTTWatchdog();

// -- Push Button Action Handler -- //
//   Press < 5s    : Reboot
//   Hold 5s - 10s : Exit Server Control Mode (and Comp Curve control), wait for the heat pump write + config save, then reboot
//   Hold 10s+     : As above, then Factory Reset (WiFi credentials + file system wiped) before the reboot
//   LED while held: Flashing Red (< 5s), Solid Red (5s - 10s), Solid Blue (10s+)
#ifndef ARDUINO_WT32_ETH01

  if (!ButtonRebootPending) {  // Button is ignored once an exit is in progress

    bool buttonIsCurrentlyPressed = (digitalRead(Reset_Button) == LOW) && !Reset_Button_pressed_at_boot;
    unsigned long currentMillis = millis();

    // -------------------------------------------------------------------
    // 1. BUTTON PRESS DETECTED (Transition to LOW)
    // -------------------------------------------------------------------
    if (buttonIsCurrentlyPressed && !buttonWasPressed) {
      buttonPressStartTime = currentMillis;
      buttonWasPressed = true;
      lastBlinkTime = currentMillis;
      ledState = true;
    }

    // -------------------------------------------------------------------
    // 2. BUTTON HELD DOWN (Active Feedback)
    // -------------------------------------------------------------------
    if (buttonIsCurrentlyPressed && buttonWasPressed) {
      unsigned long holdDuration = currentMillis - buttonPressStartTime;

      if (holdDuration < 5000) {
        // --- WHILE HOLDING (< 5s): Flash Red every 250ms --- //
        if (currentMillis - lastBlinkTime >= 250) {
          lastBlinkTime = currentMillis;
          ledState = !ledState;

#ifdef ESP8266
          digitalWrite(Red_RGB_LED, ledState ? HIGH : LOW);
          digitalWrite(Blue_RGB_LED, LOW);
#endif
#ifdef ARDUINO_M5STACK_ATOMS3
          myLED.setPixel(0, L_RED, 1);
          myLED.brightness(ledState ? LED_BRIGHT : 0, 1);
#endif
        }
      } else if (holdDuration < 10000) {
// --- EXIT THRESHOLD REACHED (5s - 10s): Solid Red, release now to exit Server Control Mode --- //
#ifdef ESP8266
        digitalWrite(Red_RGB_LED, HIGH);
        digitalWrite(Blue_RGB_LED, LOW);
#endif
#ifdef ARDUINO_M5STACK_ATOMS3
        myLED.setPixel(0, L_RED, 1);
        myLED.brightness(LED_BRIGHT, 1);
#endif
      } else {
// --- FACTORY RESET THRESHOLD REACHED (>= 10s): Solid Blue --- //
#ifdef ESP8266
        digitalWrite(Red_RGB_LED, LOW);
        digitalWrite(Blue_RGB_LED, HIGH);
#endif
#ifdef ARDUINO_M5STACK_ATOMS3
        myLED.setPixel(0, L_BLUE, 1);
        myLED.brightness(LED_BRIGHT, 1);
#endif
      }
    }

    // -------------------------------------------------------------------
    // 3. BUTTON RELEASE DETECTED (Transition to HIGH)
    // -------------------------------------------------------------------
    if (!buttonIsCurrentlyPressed && buttonWasPressed) {
      unsigned long pressDuration = currentMillis - buttonPressStartTime;
      buttonWasPressed = false;  // Reset tracking state

      if (pressDuration >= 5000) {
        // --- HOLD RELEASE (>= 5s): Exit Server Control Mode, the reboot follows once the write has completed --- //
        ExitServerControlMode();
        ModifyCompCurveState(1, false, 1, 0);
        ModifyCompCurveState(2, false, 1, 0);
        ButtonFactoryReset = (pressDuration >= 10000);  // 10s+ also wipes WiFi + file system, LED stays as it was (Red or Blue)
        ButtonRebootPending = true;
        ButtonRebootStartMillis = currentMillis;
      } else {
// --- SHORT PRESS RELEASE (< 5s): Flash Red Once, then reboot --- //
#ifdef ESP8266
        digitalWrite(Red_RGB_LED, HIGH);
        digitalWrite(Blue_RGB_LED, LOW);
#endif
#ifdef ARDUINO_M5STACK_ATOMS3
        myLED.setPixel(0, L_RED, 1);
        myLED.brightness(LED_BRIGHT, 1);
#endif
        delay(200);  // Brief feedback flash before restart
        RebootBridge();
      }
    }
  }

  // -------------------------------------------------------------------
  // 4. EXIT PENDING: Reboot once the Server Control Mode exit has been written to the FTC and the config saved
  // -------------------------------------------------------------------
  if (ButtonRebootPending) {
    bool exitDone = (cmd_queue_length == 0 && !WriteInProgress && !shouldSaveConfig);
    if (exitDone || (millis() - ButtonRebootStartMillis >= 20000)) {  // 20s safety timeout if the FTC never accepts the write
      if (ButtonFactoryReset) {
        delay(500);                   // Keep the LED visible briefly
        wifiManager.resetSettings();  // Clear WiFi credentials
        LittleFS.format();            // Wipe internal filesystem
      }
      RebootBridge();
    }
  }

#endif

  // Edge triggered on the mode seen at the previous pass. LastSystemOperationMode is only updated when 0x26 is read again (once per read cycle), so testing it
  // here stayed true on every pass until then: PostDHWTimer was re-armed and its safety cap restarted on each pass, and when the hand back conditions were already
  // met, post_dhw_flow_follower() ran CalculateCompCurve() (JSON parse, FTC write, CompCurve publish to both brokers) on every pass for up to a whole read cycle
  const uint8_t SysOpModeNow = HeatPump.Status.SystemOperationMode;
  const bool DHWRunEnded = (SysOpModeLastLoop == 1 && SysOpModeNow != 1) || (SysOpModeLastLoop == 6 && SysOpModeNow != 6);
  SysOpModeLastLoop = SysOpModeNow;

  // -- Normal DHW Boost Handler (Enter SCM > Remove DHW Prohibit > Remain or Exit SCM) -- //
  // On the same edge: a boost requested straight after an earlier hot water run was ended at once while LastSystemOperationMode still showed that run
  if (DHWRunEnded && SysOpModeNow != 1 && NormalHWBoostOperating == 1) {
    RestoreDHWBoostState();      // Restore Server Control Mode + Prohibits (left with the Short Cycle lockout if one is active)
    WriteInProgress = true;      // Wait For OK
    NormalHWBoostOperating = 0;  // Don't enter again
  }
  if (DHWRunEnded && (DHWFlowFollowingActive || DHWFollowedThisRun)) {
    PostDHWTimer = true;                  // Start timing
    postdhwfspdurationMillis = millis();  // Start the post DHW timer
    DHWFollowedThisRun = false;           // Consumed
  }                                       // For Onboard Comp Curve, recalculate FSP to prevent outdoor stopping
  if (PostDHWTimer) {                     // Window after DHW: no fixed hold time as the flow temperature fall rate depends on the installation
    post_dhw_flow_follower();             // Holds FSP 0.5C below the actual flow until the Comp Curve is reachable (15min safety cap), then hands back to the Comp Curve
  }

  // -- Defrost Handler -- //
  if (HeatPump.Status.Defrost != 0) { inDefrostWindow = true; }                                                  // Start Defrost Window
  if (HeatPump.Status.LastDefrost != 0 && HeatPump.Status.Defrost == 0) { postdfpreviousMillis = millis(); }     // Transitioned from Defrosting Stage to Normal
  if (HeatPump.Status.Defrost == 0 && (millis() - postdfpreviousMillis >= 360000)) { inDefrostWindow = false; }  // End Defrost Window


  // -- Dynamic HA Adjustment -- //
  // -- FTC7 + R290 Outdoor Limit Adjustments -- //
  if (FTCVersionLastLoop != HeatPump.Status.FTCVersion && HeatPump.Status.RefrigerantType == 2) {  // Dynamic Update HA limit for FTC7
    if (MQTTReconnect()) { PublishDiscoveryTopics(1, MQTT_BASETOPIC); }
    if (MQTT2Reconnect()) { PublishDiscoveryTopics(2, MQTT_2_BASETOPIC); }
  }
  if (ACC9LastLoop != AC.Status.C9 && AC.Status.SupportsHozVane) {  // Dynamic Vane & Fan Speeds
    if (MQTTReconnect()) { PublishA2ADiscoveryTopics(1, MQTT_BASETOPIC); }
    if (MQTT2Reconnect()) { PublishA2ADiscoveryTopics(2, MQTT_2_BASETOPIC); }
  }
  const bool ACHeatLowRangeNow = ACHeatLowRange();
  if (AC.PrevConnected && ACHeatLowRangeNow != ACHeatLowRangeLastLoop) {                       // Heat mode lowers the A2A climate minimum setpoint to 10C, other modes 16C
    if (MQTTReconnect()) { PublishA2ADiscoveryTopics(1, MQTT_BASETOPIC, AC_CLIMATE_ENTITY); }  // Only the climate entity is re-published
    if (MQTT2Reconnect()) { PublishA2ADiscoveryTopics(2, MQTT_2_BASETOPIC, AC_CLIMATE_ENTITY); }
  }
  ACHeatLowRangeLastLoop = ACHeatLowRangeNow;
  FTCVersionLastLoop = HeatPump.Status.FTCVersion;  // On FTC version capture, if criteria met then change
  ACC9LastLoop = AC.Status.C9;


  // -- Auto Discovery Trigger -- //
  if (HeatPump.PrevConnected && !A2WPrevConnectedLastLoop) {
    if (MQTTReconnect()) { PublishDiscoveryTopics(1, MQTT_BASETOPIC); }
    if (MQTT2Reconnect()) { PublishDiscoveryTopics(2, MQTT_2_BASETOPIC); }
  }
  if (AC.PrevConnected && !A2APrevConnectedLastLoop) {
    if (MQTTReconnect()) { PublishA2ADiscoveryTopics(1, MQTT_BASETOPIC); }
    if (MQTT2Reconnect()) { PublishA2ADiscoveryTopics(2, MQTT_2_BASETOPIC); }
  }
  A2WPrevConnectedLastLoop = HeatPump.PrevConnected;
  A2APrevConnectedLastLoop = AC.PrevConnected;


  // -- Outdoor Triggers on Outdoor Unit Change -- //
  // FrequencyLastLoop starts at 0, so the first 0x04 reply with the compressor already running looks like a start edge. Edges are only acted on once the first full read is done
  // (HasAnsweredDips), otherwise that false edge queues service codes 19/20 at boot and holds up the first read cycle with writes it does not need.
  // FrequencyLastLoop is still updated every pass, so a compressor that was already running at boot is not treated as an edge later.
  if (HeatPump.Status.HasAnsweredDips) {
    if (FrequencyLastLoop > 0 && HeatPump.Status.CompressorFrequency == 0) {                      // Transition of Compressor On to Off
      HeatPump.WriteServiceCodeCMD(19);                                                           // Trigger Fan Speed Request Service Code
      HeatPump.WriteServiceCodeCMD(20);                                                           // Trigger Fan Speed Request Service Code
      if (HeatPump.Status.HasGeodan) { HeatPump.WriteServiceCodeCMD(28); }                        // For Geodan Only
      if (HeatPump.Status.Defrost == 0) {                                                         // If Not Defrosting
        CompressorPeriodDurations[1] = CompressorPeriodDurations[0];                              // Transfer Last Compressor Period to Array Pos 1
        CompressorPeriodDurations[0] = (millis() / 1000) - CompressorStopStartTimer[0];           // Current Time from Stop > Stop (Seconds) to Array Pos 0
        CompressorPeriodsChanged = true;                                                          // New pair of periods to evaluate for short cycling
        CompressorStopStartTimer[0] = (millis() / 1000);                                          // Last Compressor Stop Time (Seconds)
        compressorrundurationMillis = CompressorStopStartTimer[0] - CompressorStopStartTimer[1];  // Last Compressor Run Duration (Seconds)
        if (Flow_Inc_Count > 0) { ReleaseFlowFollowing(); }                                       // If its been manipulated, hand the setpoint back and reset the Flow Temp Incrementer
      }                                                                                           //
    } else if (FrequencyLastLoop == 0 && HeatPump.Status.CompressorFrequency > 0) {               // Transition of Compressor Off to On
      HeatPump.WriteServiceCodeCMD(19);                                                           // Trigger Fan Speed Request Service Code
      HeatPump.WriteServiceCodeCMD(20);                                                           // Trigger Fan Speed Request Service Code
      if (HeatPump.Status.Defrost == 0) {                                                         // If Not Defrosting
        CompressorStopStartTimer[1] = (millis() / 1000);                                          // Last Compressor Start Time (Seconds)
        FloorRunEnded = false;                                                                    // New run: floor following allowed again
      }
    }
  }
  FrequencyLastLoop = HeatPump.Status.CompressorFrequency;

  // -- Flow Following Release (level triggered) -- //
  // The release above only fires on the compressor running > stopped edge. If the counter is still set with the compressor stopped (e.g. the stop came during a defrost),
  // nothing else clears it, and CalculateCompCurve() keeps skipping its write while it is set. The DHW followers manage the setpoint themselves, so they are left alone.
  if (Flow_Inc_Count > 0 && HeatPump.Status.HasAnsweredDips && HeatPump.Status.CompressorFrequency == 0 && !inDefrostWindow && HeatPump.Status.DHWActive != 1 && !PostDHWTimer && !DHWFlowFollowingActive) {
    ReleaseFlowFollowing();
  }

  // -- AC Webhook Writes -- //
  if (unitSettings.ac_remote_val_change) {
    unitSettings.ac_remote_val_change = false;
    AC.SetRemoteTemp(unitSettings.ac_remote_room_temp);
  }

  // -- Short Cycling Protection -- //
  // Definition of Short Cycle if there is 2 Compressor Periods in less than 20min (Stop > Run > Stop x2)
  if (CompressorPeriodsChanged && !ShortCycleProtectionActive && (CompressorPeriodDurations[0] > 0 && CompressorPeriodDurations[1] > 0) && (CompressorPeriodDurations[0] + CompressorPeriodDurations[1] < 1200)) {                             // Compressor Period < 20min (6 drops/hr)                                                                                                                                                                  // If enabled, count eq or greater than detection threshold and not active already
    CompressorPeriodsChanged = false;                                                                                                                                                                                                          // Evaluated, don't repeat (or republish) until the next compressor stop
    lockoutdurationMillis = map((CompressorPeriodDurations[0] + CompressorPeriodDurations[1]), 0, 1200, 600000, 1200000);                                                                                                                      // 0s Period = 10min lock, 1200s = 20min lockout
    if (unitSettings.fixedlockoutduration > 0) { lockoutdurationMillis = unitSettings.fixedlockoutduration * 60000; }                                                                                                                          // Overwrite auto calculation if fixed duration is specified
    lockoutpreviousMillis = millis();                                                                                                                                                                                                          // Start the timer
    if (unitSettings.shortcycleprotectionenabled && (!HeatPump.Status.ProhibitHeatingZ1 || !HeatPump.Status.ProhibitCoolingZ1 || !HeatPump.Status.ProhibitHeatingZ2 || !HeatPump.Status.ProhibitCoolingZ2 || !HeatPump.Status.ProhibitDHW)) {  // Check if prohibits are already active
      ShortCycleProtectionActive = true;
      std::array<uint8_t, 6> current_svc_state = { HeatPump.Status.SvrControlMode, HeatPump.Status.ProhibitDHW, HeatPump.Status.ProhibitHeatingZ1, HeatPump.Status.ProhibitCoolingZ1, HeatPump.Status.ProhibitHeatingZ2, HeatPump.Status.ProhibitCoolingZ2 };
      std::copy(current_svc_state.begin(), current_svc_state.end(), shortcycleprotection_svc_pre);
      HeatPump.SetSvrControlMode(1, HeatPump.Status.ProhibitDHW, 1, 1, 1, 1);                                                                             // Prohibit Everything and keep DHW status the same
      HeatPump.Status.SvrControlMode = 1;                                                                                                                 // Write Server Control Mode + Prohibits
      HeatPump.Status.ProhibitHeatingZ1 = HeatPump.Status.ProhibitCoolingZ1 = HeatPump.Status.ProhibitHeatingZ2 = HeatPump.Status.ProhibitCoolingZ2 = 1;  // Optimistic, until the FTC reports them
    }

    if (HeatPump.Status.Zone1FlowTemperatureSetpoint > 0 && abs(ControlFlowTemperature() - HeatPump.Status.Zone1FlowTemperatureSetpoint) > 4) {
      ShortCycleCauseNumber = 1;
    } else if (HeatPump.Status.SystemOperationMode == 0) {
      ShortCycleCauseNumber = 2;
    }

    ActiveControlReport();                                                                                                              // Publish MQTT on occurance
  } else if (ShortCycleProtectionActive && (shortcycleprotectionexit || (millis() - lockoutpreviousMillis > lockoutdurationMillis))) {  // Only restore if a lockout is actually active, otherwise shortcycleprotection_svc_pre is unset/stale and would write SCM off
    ExitShortCycleLockout(true);
  }
  shortcycleprotectionexit = false;  // Consumed above, or there was no lockout to exit (Active Control off / 992 with no lockout must not touch Server Control Mode)

  // -- Flow Temperature Overshoot Hysterisis -- //
  // Only while the outdoor unit is running (the FTC's +2.0C stop rule is what this protects against), after the first full read cycle, and never from a zero flow setpoint.
  // With a setpoint of 0 any flow temperature looks like a huge overshoot, and stepping up from 0 only writes a meaningless 0.5C / 1.0C setpoint to the FTC.
  // Not during the post DHW letdown: its setpoint sits below the flow on purpose, and this block would step it back up against the letdown.
  if (HeatPump.Status.HasAnsweredDips && HeatPump.Status.CompressorFrequency > 0 && HeatPump.Status.Zone1FlowTemperatureSetpoint > 0 && (HeatPump.Status.SystemOperationMode == 2 || HeatPump.Status.SystemOperationMode == 3) && unitSettings.shortcycleprotectionenabled && !PostDHWTimer) {
    if (HeatPump.Status.HeatCool == 0 && HeatPump.Status.HeatingControlModeZ1 == 1) {  // Heating and Fixed Flow
      // HeatingFlowFollower() runs once per completed FTC read (HeatPumpQueryStateEngine), which is too slow when the flow rises quickly (#91).
      // So also call it here on each new higher flow temperature. Not on every loop pass: it counts its calls before lowering the setpoint
      if ((ControlFlowTemperature() - HeatPump.Status.Zone1FlowTemperatureSetpoint > FOLLOW_STEP_DOWN_ERR + 0.05f) && (FlowTemp_Last < ControlFlowTemperature())) { HeatingFlowFollower(); }
    } else if (HeatPump.Status.HeatCool == 1 && HeatPump.Status.HeatingControlModeZ1 == HEATING_CONTROL_MODE_COOL_FLOW_TEMP) {  // Cooling and Fixed Flow
      if ((ControlFlowTemperature() - HeatPump.Status.Zone1FlowTemperatureSetpoint < -1.0) && (FlowTemp_Last > ControlFlowTemperature())) {
        // On entry of a new high flow temperature
        if (Flow_Inc_Count == 0) {
          FlowTemp_Target = HeatPump.Status.Zone1FlowTemperatureSetpoint;
          FlowFollowingActive = false;
        }                                                                                                                               // On First entry, set flow setpoint before
        if (Flow_Inc_Count < (unitSettings.max_flow_overshoot / 0.5)) {                                                                 // Maximum decreases is 0.5C * setting
          HeatPump.SetFlowSetpoint((HeatPump.Status.Zone1FlowTemperatureSetpoint - 0.5), HeatPump.Status.HeatingControlModeZ1, ZONE1);  // Need to avoid overwriting by onboard weather curve..
          HeatPump.Status.Zone1FlowTemperatureSetpoint -= 0.5;
          write_thermostats();
          Flow_Inc_Count++;  // This will be cancelled at the next compressor stop
        }
        if (HeatPump.Status.Zone1FlowTemperatureSetpoint > Z1_CurveFSP) {  // Cancel Flow Following if FSP exceeds Comp Curve Target
          FlowTemp_Target = HeatPump.Status.Zone1FlowTemperatureSetpoint;
          FlowFollowingActive = false;
        }
      } else if ((Flow_Inc_Count > 0) && (ControlFlowTemperature() - HeatPump.Status.Zone1FlowTemperatureSetpoint > -0.5)) {          // Flow Temp reducer if within 0.5C
        HeatPump.SetFlowSetpoint((HeatPump.Status.Zone1FlowTemperatureSetpoint + 0.5), HeatPump.Status.HeatingControlModeZ1, ZONE1);  // Need to avoid overwriting by onboard weather curve..
        HeatPump.Status.Zone1FlowTemperatureSetpoint += 0.5;
        write_thermostats();
        Flow_Inc_Count--;                                          // This will be cancelled at the next compressor stop
        if (Flow_Inc_Count == 0) { FlowFollowingActive = false; }  // End Flow Following
      }
    }
    FlowTemp_Last = ControlFlowTemperature();  // Last Loop Flow Temperature
  } else {
    FlowTemp_Last = ControlFlowTemperature();  // Keep tracking while gated, so the first pass after it opens is not a false rising edge from a stale or zero value
  }

  // -- Exit Onboard Compensation Curve if System Operation Modes Change -- //
  if (unitSettings.z1_active && HeatPump.Status.HasAnsweredDips && (HeatPump.Status.HeatingControlModeZ1 != 1 && HeatPump.Status.HeatingControlModeZ1 != 4)) { ModifyCompCurveState(1, false, 1, 0); }
  if (unitSettings.z2_active && HeatPump.Status.HasAnsweredDips && (HeatPump.Status.HeatingControlModeZ2 != 1 && HeatPump.Status.HeatingControlModeZ2 != 4)) { ModifyCompCurveState(2, false, 1, 0); }

  // -- Energy Cumulative Counter -- //
  if (HeatPump.Status.DateTimeStamp.tm_hour == 0 && HeatPump.Status.DateTimeStamp.tm_mday != lastResetDay) {  // When the day changes (midnight)
    std::array<double, 6> today_energy = { cumulativeEnergyToday[0], cumulativeEnergyToday[1], cumulativeEnergyToday[2], cumulativeEnergyToday[3], cumulativeEnergyToday[4], cumulativeEnergyToday[5] };
    std::copy(today_energy.begin(), today_energy.end(), cumulativeEnergyYesterday);  // Move today into Yeseterday
    std::array<double, 6> clear_energy = { 0, 0, 0, 0, 0, 0 };                       // Set all 0
    std::copy(clear_energy.begin(), clear_energy.end(), cumulativeEnergyToday);      // Move 0 to todays
    lastResetDay = HeatPump.Status.DateTimeStamp.tm_mday;                            // Mark this day as completed
  }

  // -- MELCloud Timeout -- //
  if (MELCloud_Adapter_Connected) {
    if (millis() - MELCloud.LastMELCloudMessage() >= 60000) {  // If there is no MELCloud Message for 60s consider it disconnected
      MELCloud_Adapter_Connected = false;
      MELCloud.Connected = false;  // Left set, the next loop marked the adapter as connected again
    }
  } else {
    if (MELCloud.Connected) { MELCloud_Adapter_Connected = true; }  // If a MELCloud Message appears, set true again
  }


  // -- CPU Loop Time End -- //
  CPULoopSpeed = micros() - looppreviousMicros;  // Loop Speed End Monitor
  if (CPULoopSpeed > CPULoopSpeedMax) { CPULoopSpeedMax = CPULoopSpeed; }
}


// Automatic restarts wait for anything that would be lost by one. A Short Cycle lockout or DHW boost keeps the user's Server Control Mode + prohibits in memory
// only, so a restart part way through would leave the zones prohibited with nothing to put them back.
// OverdueFor: how long the restart has been due (ms). It goes ahead after RESTART_HOLD_MAX, as a heat pump link that is also down could hold it forever.
bool RestartAllowed(unsigned long OverdueFor) {
  if (OverdueFor >= RESTART_HOLD_MAX) { return true; }
  if (ShortCycleProtectionActive || NormalHWBoostOperating == 1 || update_in_progress || shouldSaveConfig) { return false; }
  if (HeatPump.Status.HasAnsweredDips && (cmd_queue_length > 0 || WriteInProgress)) { return false; }  // Writes are held until the first read cycle, so do not wait for them before it
  return true;
}

// False when neither MQTT broker has been set up, e.g. a bridge used only with MELCloud: having no broker connected is then normal, not an outage
bool BrokerConfigured(void) {
  const bool Broker1Set = strcmp(mqttSettings.hostname, "IPorDNS") != 0 && strcmp(mqttSettings.hostname, "") != 0;
  const bool Broker2Set = strcmp(mqttSettings.hostname2, "IPorDNS") != 0 && strcmp(mqttSettings.hostname2, "") != 0;
  return Broker1Set || Broker2Set;
}

// WiFi reports connected (or Ethernet), but no MQTT broker is. handleMQTTState only repeats the same connection, and the WiFi handler restarts on WiFi.status(),
// which can stay at connected after the link has gone (the ESP32 core leaves it unchanged when the disconnect reason is AUTH_EXPIRE).
// First the WiFi is reconnected. If there is still no broker after an hour the bridge restarts, but only if one has been connected since boot: with the broker
// switched off for days that is a single restart, not one every hour.
void MQTTWatchdog(void) {
  static bool ConnectedSinceBoot = false;
  static unsigned long LastPass = 0;
  static unsigned long DownFor = 0;  // Counts only while the network is up, a WiFi loss has its own handling
#ifndef ARDUINO_WT32_ETH01
  static unsigned long NextWiFiReset = MQTT_WIFI_RESET_FIRST;
#endif

  const unsigned long Now = millis();
  const unsigned long Elapsed = Now - LastPass;
  LastPass = Now;

  const bool Connected = MQTTClient1.connected() || MQTTClient2.connected();
  if (Connected) { ConnectedSinceBoot = true; }
  if (Connected || !BrokerConfigured()) {
    DownFor = 0;
#ifndef ARDUINO_WT32_ETH01
    NextWiFiReset = MQTT_WIFI_RESET_FIRST;
#endif
    return;
  }
#ifndef ARDUINO_WT32_ETH01
  if (WiFi.status() != WL_CONNECTED || wifiManager.getConfigPortalActive()) { return; }
#endif
  if (DownFor < 0x7FFFFFFFUL) { DownFor += Elapsed; }

  if (ConnectedSinceBoot && DownFor >= MQTT_RESTART_AFTER && RestartAllowed(DownFor - MQTT_RESTART_AFTER)) {
    DEBUG_PRINTLN(F("No MQTT broker for 60 min, restarting"));
    delay(200);
    RebootBridge();
  }
#ifndef ARDUINO_WT32_ETH01
  if (DownFor >= NextWiFiReset) {
    NextWiFiReset = DownFor + MQTT_WIFI_RESET_REPEAT;
    DEBUG_PRINTLN(F("WiFi connected but no MQTT broker, reconnecting WiFi"));
#ifdef ESP8266
    WiFi.reconnect();
#else
    WiFi.disconnect(false, false, 1000);  // Wait for the link to drop: begin() does nothing while still connected
    WiFi.begin();                         // If this fails, the WiFi handler restarts the bridge after 5 min
#endif
  }
#endif
}


void RebootBridge(void) {
#ifdef ESP8266
  ESP.reset();
#endif
#ifdef ESP32
  ESP.restart();
#endif
}

// Ends a Short Cycle lockout: Server Control Mode + zone prohibits go back to the state saved when it started.
// The lockout never changes the DHW prohibit, so the live value is written back rather than the copy taken at the start. A DHW prohibit changed during the
// lockout (MQTT, DHW boost or the main controller) would otherwise be reverted on expiry: a prohibit removed would be put back (cutting a DHW run short),
// and a prohibit applied would be removed, and that 1 > 0 transition starts a DHW run nobody asked for (GitHub issue #87).
// WriteToFTC = false when the caller writes Server Control Mode + prohibits itself straight after, from the Status values set here (DHW boost start).
void ExitShortCycleLockout(bool WriteToFTC) {
  ShortCycleProtectionActive = false;
  shortcycleprotectionexit = false;
  if (WriteToFTC) {
    HeatPump.SetSvrControlMode(shortcycleprotection_svc_pre[0], HeatPump.Status.ProhibitDHW, shortcycleprotection_svc_pre[2], shortcycleprotection_svc_pre[3], shortcycleprotection_svc_pre[4], shortcycleprotection_svc_pre[5]);  // Restore Server Control Mode + Zone Prohibits
  }
  HeatPump.Status.SvrControlMode = shortcycleprotection_svc_pre[0];
  HeatPump.Status.ProhibitHeatingZ1 = shortcycleprotection_svc_pre[2];  // Optimistic, until the FTC reports them
  HeatPump.Status.ProhibitCoolingZ1 = shortcycleprotection_svc_pre[3];
  HeatPump.Status.ProhibitHeatingZ2 = shortcycleprotection_svc_pre[4];
  HeatPump.Status.ProhibitCoolingZ2 = shortcycleprotection_svc_pre[5];
  CompressorPeriodDurations[0] = CompressorPeriodDurations[1] = lockoutdurationMillis = ShortCycleCauseNumber = 0;  // Reset the compressor timers, lockout duration and cause factor
  ActiveControlReport();                                                                                            // Publish MQTT on occurance
}

// Normal DHW Boost start: records the Server Control Mode + prohibits to put back when the boost ends.
// Removing the DHW prohibit starts a DHW run straight away (DHW takes priority), so the compressor runs regardless and a Short Cycle lockout has nothing left
// to do: it is ended first, and the boost then records the user's state, not the lockout's. Both callers write Server Control Mode + prohibits straight after
// this, using the zone prohibits restored into Status here, so the lockout exit itself is not written separately.
void SaveDHWBoostState(void) {
  if (ShortCycleProtectionActive) {
    DEBUG_PRINTLN(F("DHW Boost requested: ending Short Cycle lockout"));
    ExitShortCycleLockout(false);
  }
  std::array<uint8_t, 6> current_svc_state = { HeatPump.Status.SvrControlMode, HeatPump.Status.ProhibitDHW, HeatPump.Status.ProhibitHeatingZ1, HeatPump.Status.ProhibitCoolingZ1, HeatPump.Status.ProhibitHeatingZ2, HeatPump.Status.ProhibitCoolingZ2 };
  std::copy(current_svc_state.begin(), current_svc_state.end(), dhw_svc_pre);
}

// Normal DHW Boost end: puts back the state recorded at the start.
// Safety net: a lockout starting during a boost needs two compressor stops within the boost and the first normally ends the DHW run, so this should not occur.
// If it does, the zone prohibits stay locked out and the user's Server Control Mode is handed to the lockout, which captured Server Control Mode = 1 from the
// boost and would otherwise leave it on at expiry. The DHW prohibit is restored either way: the lockout never changes it.
void RestoreDHWBoostState(void) {
  if (ShortCycleProtectionActive) {
    shortcycleprotection_svc_pre[0] = dhw_svc_pre[0];
    HeatPump.SetSvrControlMode(1, dhw_svc_pre[1], 1, 1, 1, 1);  // Keep the lockout in place
    HeatPump.Status.SvrControlMode = 1;
  } else {
    HeatPump.SetSvrControlMode(dhw_svc_pre[0], dhw_svc_pre[1], dhw_svc_pre[2], dhw_svc_pre[3], dhw_svc_pre[4], dhw_svc_pre[5]);  // Restore Server Control Mode + Prohibits
    HeatPump.Status.SvrControlMode = dhw_svc_pre[0];
  }
  HeatPump.Status.ProhibitDHW = dhw_svc_pre[1];  // Publish the status just written (also read by the lockout exit, which restores the live DHW prohibit)
}

// Records whether the user has put the heat pump into Server Control Mode (MQTT command), saved to config.json only when it changes.
// The prohibit states themselves are held by the FTC, so they are not stored here.
void SaveSCMIntent(void) {
  SCMRestorePending = false;                                                  // The latest user command supersedes any restore still pending
  SCMFailsafeTripped = false;                                                 // Server Control Mode set over MQTT again, clear the failsafe status
  if (ShortCycleProtectionActive || NormalHWBoostOperating == 1) { return; }  // Temporary use of Server Control Mode by the bridge is not the user's state
  bool active = (HeatPump.Status.SvrControlMode != 0);
  if (active != unitSettings.scm_active) {
    unitSettings.scm_active = active;
    shouldSaveConfig = true;  // Only write the file when something differs
  }
}

// After a reboot, re-enter Server Control Mode if it was active. Waits for MQTT (either broker) and the first full A2W read cycle, which
// brings in the prohibit states held by the FTC, so they are written back exactly as they are.
void RestoreServerControlMode(void) {
  if (!SCMRestorePending) { return; }
  if (!(MQTTClient1.connected() || MQTTClient2.connected())) { return; }        // MQTT must have connected first
  if (!HeatPump.PrevConnected || !HeatPump.Status.HasAnsweredDips) { return; }  // A2W only, and writes are held until the first read cycle is complete
  if (cmd_queue_length > 0 || WriteInProgress) { return; }                      // Never stack on top of another write
  SCMRestorePending = false;                                                    // Once per boot
  if (!unitSettings.scm_active) { return; }
  printCurrentTime();
  if (HeatPump.Status.SvrControlMode != 0) {  // The FTC is still in Server Control Mode, nothing to restore
    DEBUG_PRINTLN(F("Server Control Mode still active on the FTC"));
    return;
  }
  DEBUG_PRINTLN(F("MQTT connected, restoring Server Control Mode"));
  HeatPump.SetSvrControlMode(1, HeatPump.Status.ProhibitDHW, HeatPump.Status.ProhibitHeatingZ1, HeatPump.Status.ProhibitCoolingZ1, HeatPump.Status.ProhibitHeatingZ2, HeatPump.Status.ProhibitCoolingZ2);
  WriteInProgress = true;              // Wait For OK, as the MQTT command handlers do
  HeatPump.Status.SvrControlMode = 1;  // Publish the status just written
}

// Leaves Server Control Mode (push button or MQTT failsafe) and clears the saved state so it is not restored on the next boot
void ExitServerControlMode(void) {
  if (HeatPump.PrevConnected) {  // A2W only, an A2A unit has no Server Control Mode and a queued A2W write would never clear
    HeatPump.SetSvrControlMode(0, HeatPump.Status.ProhibitDHW, HeatPump.Status.ProhibitHeatingZ1, HeatPump.Status.ProhibitCoolingZ1, HeatPump.Status.ProhibitHeatingZ2, HeatPump.Status.ProhibitCoolingZ2);
    WriteInProgress = true;  // Wait For OK, as the MQTT command handlers do
    HeatPump.Status.SvrControlMode = 0;
  }
  unitSettings.scm_active = false;
  SCMRestorePending = false;
  shouldSaveConfig = true;
}

// Server Control Mode failsafe (GitHub issue #83, discussion #86): once neither MQTT broker has been connected for SCM_FAILSAFE_MS, leave Server Control Mode
// so the FTC goes back to its own schedules, instead of holding the last prohibits (heating or hot water off) until Home Assistant returns.
// Server Control Mode is then not put back by the bridge: the saved state is cleared as the push button exit does, so neither a later reboot nor a restore
// still pending from boot turns it back on with stale prohibits when a broker returns. Home Assistant turns it on again when it is ready.
// - A Short Cycle Protection lockout in progress on top of the user's Server Control Mode finishes resting the compressor, then leaves Server Control Mode
//   instead of putting it back. A lockout started while Server Control Mode was off is the bridge's own and ends on its timer as normal.
// - A DHW Boost in progress is ended (the hot water run itself is left to the FTC), otherwise its restore would put Server Control Mode back on.
// - Does nothing when no broker is set up: Server Control Mode was then set by something else (e.g. MELCloud).
// - The automatic restarts wait for the exit to be written and saved, and for a lockout to finish, see RestartAllowed().
// - If the FTC still reports Server Control Mode after an attempt (the write did not latch, or something else set it), the exit is retried every
//   SCM_FAILSAFE_RETRY_MS, at most SCM_FAILSAFE_MAX_ATTEMPTS times per outage.
void ServerControlModeFailsafe(void) {
#ifdef ARDUINO_WT32_ETH01
  const bool NetworkUp = eth_connected;
#else
  const bool NetworkUp = (WiFi.status() == WL_CONNECTED);  // Stops the timer as soon as WiFi drops (the brokers only time out later), so it runs alongside the 5 min WiFi restart
#endif
  if (!BrokerConfigured() || (NetworkUp && (MQTTClient1.connected() || MQTTClient2.connected()))) {
    MQTTLastConnectedMillis = millis();
    SCMFailsafeAttempts = 0;  // Each outage gets its own attempts
    return;
  }
  if (millis() - MQTTLastConnectedMillis < SCM_FAILSAFE_MS) { return; }

  // No broker for 5 min: from here Server Control Mode must not come back on by itself, whether or not the FTC is in it now
  SCMRestorePending = false;
  if (unitSettings.scm_active) {
    unitSettings.scm_active = false;
    shouldSaveConfig = true;
  }

  if (!SCMFailsafeDue()) { return; }
  if (cmd_queue_length > 0 || WriteInProgress) { return; }  // Never stack on top of another write

  SCMFailsafeAttempts++;
  SCMFailsafeAttemptMillis = millis();
  SCMFailsafeTripped = true;
  printCurrentTime();
  if (ShortCycleProtectionActive) {  // SCMFailsafeDue() only gets here when the user was in Server Control Mode before the lockout
    DEBUG_PRINTLN(F("No MQTT broker for 5 min, Server Control Mode will be left when the Short Cycle lockout ends"));
    shortcycleprotection_svc_pre[0] = 0;  // ExitShortCycleLockout() then writes Server Control Mode off instead of putting it back
    return;
  }
  DEBUG_PRINTLN(F("No MQTT broker for 5 min, leaving Server Control Mode"));
  NormalHWBoostOperating = 0;  // A DHW Boost restore would put the Server Control Mode saved at its start back on
  ExitServerControlMode();
}

// True when the failsafe has an exit to make (it may still be waiting for another write to finish)
bool SCMFailsafeDue(void) {
  if (millis() - MQTTLastConnectedMillis < SCM_FAILSAFE_MS) { return false; }               // A broker was connected within the last 5 min
  if (!HeatPump.PrevConnected || !HeatPump.Status.HasAnsweredDips) { return false; }        // A2W only, and the FTC's Server Control Mode state must have been read
  if (HeatPump.Status.SvrControlMode == 0) { return false; }                                // Not in Server Control Mode (or an exit is written and not yet read back)
  if (ShortCycleProtectionActive && shortcycleprotection_svc_pre[0] == 0) { return false; }  // The lockout's own Server Control Mode (or already handed over), it ends on its timer
  if (SCMFailsafeAttempts >= SCM_FAILSAFE_MAX_ATTEMPTS) { return false; }
  if (SCMFailsafeAttempts > 0 && millis() - SCMFailsafeAttemptMillis < SCM_FAILSAFE_RETRY_MS) { return false; }  // Give the last attempt time to be written and read back
  return true;
}

// Zone prohibit set from a climate entity. Index is the position in the saved copies: 2 = Z1 Heating, 3 = Z1 Cooling, 4 = Z2 Heating, 5 = Z2 Cooling
void SetZoneProhibit(uint8_t Index, uint8_t OnOff) {
  const uint8_t Flags[4] = { TX_MESSAGE_SETTING_HEAT_Z1_INH_Flag, TX_MESSAGE_SETTING_COOL_Z1_INH_Flag, TX_MESSAGE_SETTING_HEAT_Z2_INH_Flag, TX_MESSAGE_SETTING_COOL_Z2_INH_Flag };
  uint8_t* const Live[4] = { &HeatPump.Status.ProhibitHeatingZ1, &HeatPump.Status.ProhibitCoolingZ1, &HeatPump.Status.ProhibitHeatingZ2, &HeatPump.Status.ProhibitCoolingZ2 };
  if (Index < 2 || Index > 5) { return; }
  dhw_svc_pre[Index] = shortcycleprotection_svc_pre[Index] = OnOff;  // Keep the boost + lockout saved copies current
  if (ShortCycleProtectionActive) { return; }                        // The lockout holds every zone prohibit on. The saved copy just changed is written when it ends
  if (*Live[Index - 2] == OnOff) { return; }                         // Nothing to change
  MQTTWriteReceived("MQTT Climate Mode Prohibit", 16);
  HeatPump.SetProhibits(Flags[Index - 2], OnOff);
  *Live[Index - 2] = OnOff;
}

// The same type of control (Temperature, Flow or Compensation) in the direction asked for. Dry Up has no cooling equivalent and is returned as it is
uint8_t ControlModeInDirection(uint8_t Mode, bool Cool) {
  switch (Mode) {
    case HEATING_CONTROL_MODE_ZONE_TEMP:
    case HEATING_CONTROL_MODE_COOL_ZONE_TEMP: return Cool ? HEATING_CONTROL_MODE_COOL_ZONE_TEMP : HEATING_CONTROL_MODE_ZONE_TEMP;
    case HEATING_CONTROL_MODE_FLOW_TEMP:
    case HEATING_CONTROL_MODE_COOL_FLOW_TEMP: return Cool ? HEATING_CONTROL_MODE_COOL_FLOW_TEMP : HEATING_CONTROL_MODE_FLOW_TEMP;
    case HEATING_CONTROL_MODE_COMPENSATION:
    case HEATING_CONTROL_MODE_COOL_COMPENSATION: return Cool ? HEATING_CONTROL_MODE_COOL_COMPENSATION : HEATING_CONTROL_MODE_COMPENSATION;
    default: return Mode;
  }
}

// Mode command (heat / cool / off) from a zone climate entity (#97).
// Heat and cool set the direction of the whole system: one zone cannot heat while the other cools, so both zones are written in one message.
// Complex 2 zone: each zone keeps its own type of control, e.g. Heating Temperature + Heating Flow. Simple 2 zone: Zone 2 must be in the same mode as Zone 1.
// A zone already in that direction is not a change: its mode stays as it is and its Onboard Compensation Curve stays on.
// The prohibits are per zone. Off prohibits this zone in the direction the system is running, heat and cool remove that prohibit, matching how the entity
// works out its state (#88). They only work in Server Control Mode, so without it Off is ignored, and heat / cool only change the direction.
void ZoneClimateMode(uint8_t Zone, const String& Request) {
  const bool Off = (Request == "off");
  const bool Cool = (Request == "cool");
  const bool Has2Zone = HeatPump.Status.Has2Zone;
  const bool Complex2Zone = Has2Zone && !HeatPump.Status.Simple2Zone;  // Zone 2 has a mode of its own
  if (!Off && !Cool && Request != "heat") { return; }
  if (!HeatPump.Status.HasAnsweredDips) { return; }  // A2W only, and the settings below are not known until the first read cycle is complete
  if (Zone == 2 && !Has2Zone) { return; }            // No Zone 2

  // The user's Server Control Mode, not the temporary use of it by a DHW boost or a Short Cycle lockout
  uint8_t UserSCM = HeatPump.Status.SvrControlMode;
  if (NormalHWBoostOperating == 1) {
    UserSCM = dhw_svc_pre[0];
  } else if (ShortCycleProtectionActive) {
    UserSCM = shortcycleprotection_svc_pre[0];
  }
  const uint8_t Heating = (Zone == 1) ? 2 : 4;  // Index of this zone's heating prohibit, cooling is the next one

  if (Off) {
    if (UserSCM) {
      SetZoneProhibit(Heating + (HeatPump.Status.HeatCool == 1 ? 1 : 0), 1);
    } else {
      DEBUG_PRINTLN(F("Climate mode off ignored: needs Server Control Mode"));
    }
    return;
  }

  const uint8_t OldZ1 = HeatPump.Status.HeatingControlModeZ1;
  const uint8_t OldZ2 = HeatPump.Status.HeatingControlModeZ2;
  if (Cool && (!HeatPump.Status.HasCooling || OldZ1 == HEATING_CONTROL_MODE_DRY_UP || (Complex2Zone && OldZ2 == HEATING_CONTROL_MODE_DRY_UP))) {
    DEBUG_PRINTLN(F("Climate mode cool ignored: cooling is not enabled on the FTC, or Dry Up is running"));
    return;
  }

  if (UserSCM) { SetZoneProhibit(Heating + (Cool ? 1 : 0), 0); }

  const uint8_t NewZ1 = ControlModeInDirection(OldZ1, Cool);
  uint8_t NewZ2 = OldZ2;
  if (Complex2Zone) {
    NewZ2 = ControlModeInDirection(OldZ2, Cool);
  } else if (Has2Zone) {
    NewZ2 = NewZ1;
  }
  if (NewZ1 == OldZ1 && (!Complex2Zone || NewZ2 == OldZ2)) { return; }  // Already in this direction. Zone 1 decides unless Zone 2 has a mode of its own

  MQTTWriteReceived("MQTT Climate Mode Direction", 4);
  if (Has2Zone) {
    HeatPump.SetHeatingControlModes(NewZ1, NewZ2);
  } else {
    HeatPump.SetHeatingControlMode(NewZ1, SET_HEATING_CONTROL_MODE_Z1);
  }
  HeatPump.Status.HeatingControlModeZ1 = NewZ1;
  HeatPump.Status.HeatingControlModeZ2 = NewZ2;
  HeatPump.Status.HeatCool = Cool ? 1 : 0;  // Optimistic, until the FTC reports it, so an Off straight after prohibits the right direction

  // The rest is as the Zone Operation Mode commands do for the same change
  if (NewZ1 != OldZ1) {
    if (NewZ1 == HEATING_CONTROL_MODE_FLOW_TEMP) { HeatPump.SetFlowSetpoint(HeatPump.Status.Zone1FlowTemperatureSetpoint, NewZ1, ZONE1); }
    if ((NewZ1 == HEATING_CONTROL_MODE_FLOW_TEMP || NewZ1 == HEATING_CONTROL_MODE_COOL_FLOW_TEMP) && unitSettings.z1_active) { ModifyCompCurveState(1, false, 1, 0); }
  }
  if (Complex2Zone && NewZ2 != OldZ2) {
    if (NewZ2 == HEATING_CONTROL_MODE_FLOW_TEMP) { HeatPump.SetFlowSetpoint(HeatPump.Status.Zone2FlowTemperatureSetpoint, NewZ2, ZONE2); }
    if ((NewZ2 == HEATING_CONTROL_MODE_FLOW_TEMP || NewZ2 == HEATING_CONTROL_MODE_COOL_FLOW_TEMP) && unitSettings.z2_active) { ModifyCompCurveState(2, false, 1, 0); }
  }
  if (NewZ1 == HEATING_CONTROL_MODE_ZONE_TEMP || NewZ1 == HEATING_CONTROL_MODE_COOL_ZONE_TEMP) { write_thermostats(); }
}

void HandleConnectionAttempts(void) {
  if (!HeatPump.HeatPumpConnected() && !AC.HeatPumpConnected()) {
    if (Connection_attempt_counter > 20) {  // Request/Attempt disconnect if no reply
      DEBUG_PRINTLN(F("No reply after 20+ attempts, forcing disconnect first..."));
      HeatPump.Disconnect();
      AC.Disconnect();
    }

#ifdef ARDUINO_M5STACK_ATOMS3
    // Swap to the other pins and test the connection
    if (CableConnected) {
      DEBUG_PRINTLN("Trying to connect via Proxy Circuit Board");
      HEATPUMP_STREAM.begin(SERIAL_BAUD, SERIAL_CONFIG, FTCProxy_RxPin, FTCProxy_TxPin);  // Rx, Tx
      HeatPump.SetStream(&HEATPUMP_STREAM);                                               // Set & Connect
      AC.SetStream(&HEATPUMP_STREAM);                                                     // Set & Connect
      CableConnected = false;
    } else {
      DEBUG_PRINTLN("Trying to connect via Cable");
      HEATPUMP_STREAM.begin(SERIAL_BAUD, SERIAL_CONFIG, FTCCable_RxPin, FTCCable_TxPin);  // Rx, Tx
      HeatPump.SetStream(&HEATPUMP_STREAM);
      AC.SetStream(&HEATPUMP_STREAM);
      CableConnected = true;
    }
#else
    // For WT32 Ethernet and ESP8266 Devices switching between A2A and A2W Connect Messages
    HeatPump.Connect();
    if (!HeatPump.HeatPumpConnected()) {  // If the A2W Request was not successful
      AC.Connect();
    }
#endif
    Connection_attempt_counter++;
  }
  TriggerStateMachines();
}


// Recovery for a link that was up before (A2W or A2A type already known) and has since gone silent.
// Retries only the known type, forces a Disconnect() after 20 failed attempts, then starts a new round.
void HandleReconnection(void) {
  if (millis() - HP_ReconnectLastMs < HP_RECONNECT_INTERVAL_MS) { return; }
  HP_ReconnectLastMs = millis();

  if (Connection_attempt_counter > 20) {  // Request/Attempt disconnect if no reply
    DEBUG_PRINTLN(F("No reply after 20+ attempts, forcing disconnect first..."));
    if (HeatPump.PrevConnected) {
      HeatPump.Disconnect();
    } else {
      AC.Disconnect();
    }
    Connection_attempt_counter = 0;  // Start the next round of 20
  }

  if (HeatPump.PrevConnected) {
    HeatPump.Connect();
  } else {
    AC.Connect();
  }
  Connection_attempt_counter++;

  if (HeatPump.HeatPumpConnected() || AC.HeatPumpConnected()) {
    // The link answered. Leave Connected set so loop() sees it (resets the counter) - the normal 30s timer restarts the reads.
    HeatPump.PauseStateMachine = false;  // Disconnect()/StopStateMachine() can leave reads paused
    AC.PauseStateMachine = false;

    // Show what can still block the reads (HeatPumpQueryStateEngine only reads when cmd_queue_length == 0)
    DEBUG_PRINT(F("Reconnected. Read gates -> cmd_queue_length: "));
    DEBUG_PRINT(cmd_queue_length);
    DEBUG_PRINT(F(", WriteInProgress: "));
    DEBUG_PRINT(WriteInProgress);
    DEBUG_PRINT(F(", HasAnsweredDips: "));
    DEBUG_PRINT(HeatPump.Status.HasAnsweredDips);
    DEBUG_PRINT(F(", A2W PrevConnected: "));
    DEBUG_PRINT(HeatPump.PrevConnected);
    DEBUG_PRINT(F(", A2A PrevConnected: "));
    DEBUG_PRINTLN(AC.PrevConnected);
  }
}


void TriggerStateMachines(void) {
  ftcpreviousMillis = millis();
  if (AC.HeatPumpConnected()) {
    DEBUG_PRINTLN("Trigger AC Status State Machine");
    AC.TriggerStatusStateMachine();
  } else {
    DEBUG_PRINTLN("AC Disconnected");
  }

  if (HeatPump.HeatPumpConnected()) {
    DEBUG_PRINTLN("Trigger A2W Status State Machine");
    HeatPump.TriggerStatusStateMachine();
  } else {
    DEBUG_PRINTLN("A2W Disconnected");
  }

  if (MQTTClient1.connected() || MQTTClient2.connected()) {  // connected() only: handleMQTTState runs in this same pass every 30s, so MQTTReconnect() here was a second blocking attempt
    StatusReport();
  }
}


void HeatPumpQueryStateEngine(void) {
  //DEBUG_PRINTLN("HeatPumpQueryStateEngine");
  if (AC.PrevConnected) {
    if (ac_cmd_queue_length == 0) {  // If there is no commands awaiting written
      //DEBUG_PRINTLN("AC Status State Machine");
      AC.StatusStateMachine();  // Full Read trigged by CurrentMessage
    }
    if (AC.UpdateComplete()) {
      DEBUG_PRINTLN(F("A2A Update Complete"));
      if (!AC.Status.C9) { AC.GetVersion(0xC9); }                  // 0xC9
      if (!AC.Status.CD && AC.Status.C9) { AC.GetVersion(0xCD); }  // 0xCD is requested after C9
      if (!AC.Status.CE && AC.Status.C9) { AC.GetVersion(0xCE); }  // 0xCE - Unknown at the moment who/when this should be requested
      FTCLoopSpeed = millis() - ftcpreviousMillis;                 // Loop Speed End
      PublishAllACReports();
    }
  } else if (HeatPump.PrevConnected) {
    // Reads wait for the write queue to empty, but writes are held until HasAnsweredDips is set (last message of the first read cycle).
    // So until then a queued write must not stop the reads, otherwise the reads that would release it never complete.
    if (cmd_queue_length == 0 || !HeatPump.Status.HasAnsweredDips) {
      //DEBUG_PRINTLN("A2W Status State Machine");
      HeatPump.StatusStateMachine();  // Full Read trigged by CurrentMessage
    }
    // Call Once Full Update is complete
    if (HeatPump.UpdateComplete()) {
      DEBUG_PRINTLN(F("A2W Update Complete"));
      FTCLoopSpeed = millis() - ftcpreviousMillis;  // Loop Speed End

      bool primaryMQTTok = MQTTClient1.connected();  // connected() only, reconnects are left to handleMQTTState / handleMQTT2State (blocking connect)
      bool secondaryMQTTok = MQTTClient2.connected();

      if (HeatPump.Status.FTCVersion == 0) { HeatPump.GetFTCVersion(); }
      if (!HeatPump.Status.HasAnsweredDips) {
        if (primaryMQTTok || secondaryMQTTok) {
          StatusReport();
          CalculateCompCurve();
        }
      } else {
        LearnFloor();           // Once per completed read: fresh frequency / OAT / mode
        HeatingFlowFollower();  // Anti-Stop flow following (heating, fixed flow) works on fresh flow + FSP values
        HeatPump.SVCUpdateComplete();
        HeatPump.StatusSVCMachine();  // Call service codes
        if (primaryMQTTok || secondaryMQTTok) {
          PublishAllReports();
        }
      }
    }
  }
}


void HeatPumpQuerySVCEngine(void) {
  HeatPump.StatusSVCMachine();
}

void WriteStateEngine(void) {
  if (HeatPump.PrevConnected && HeatPump.Status.HasAnsweredDips) {  // Writes use settings recorded during the first read cycle, so wait for it
    HeatPump.WriteStateMachine();
  } else {
    // A2W writes are held until the first read cycle is complete, and WriteStateMachine() is what normally clears a read pause,
    // so clear it here or a pause latched before the first full read never lifts.
    if (HeatPump.PrevConnected) { HeatPump.PauseStateMachine = false; }
    if (AC.PrevConnected) {
      cmd_queue_length = 0;  // A2W commands can't be written to an A2A unit, so drop them
      cmd_queue_position = 1;
      AC.WriteStateMachine();
    }
  }
}



void MELCloudQueryReplyEngine(void) {
  // 0xCE can only be answered once the unit has supplied it. Until then the reply waits, without holding up the handshake or heartbeat replies below
  const bool AwaitingCE = (MELCloud.Status.ActiveMessage == 0xCE && !AC.Status.CE);
  if (MELCloud.Status.ReplyNow && !AwaitingCE) {
    if (MELCloud.Status.ActiveMessage == 0x28 && MELCloud.Status.MEL_Online) {          // Toggle the Online High (MELCloud Only)
      Array0x28[11] = 1;                                                                // Set the FTC Bit
    } else if (MELCloud.Status.ActiveMessage == 0x28 && !MELCloud.Status.MEL_Online) {  // For other requests, low
      Array0x28[11] = 0;                                                                // Set the FTC Bit
    }
    MELCloud.ReplyStatus(MELCloud.Status.ActiveMessage);                     // Reply with the OK Message to MELCloud
    MELCloud.Status.ReplyNow = false;
    if (MELCloud.Status.ActiveMessage == 0x32 || MELCloud.Status.ActiveMessage == 0x33 || MELCloud.Status.ActiveMessage == 0x34 || MELCloud.Status.ActiveMessage == 0x35) {  // The write commands for A2W
      if (!unitSettings.BlockWriteFromMELCloud) { HeatPump.WriteMELCloudCMD(MELCloud.Status.ActiveMessage); }
    } else if (MELCloud.Status.ActiveMessage == 0x40 || MELCloud.Status.ActiveMessage == 0x41 || MELCloud.Status.ActiveMessage == 0x3F) {  // A2A Write Commands
      if (!unitSettings.BlockWriteFromMELCloud) { AC.WriteMELCloudCMD(MELCloud.Status.ActiveMessage); }
    }
  } else if ((HeatPump.PrevConnected) && (MELCloud.Status.ConnectRequest) && (HeatPump.Status.FTCVersion != 0) && HeatPump.Status.HasAnsweredDips) {
    MELCloud.ConnectA2W();  // Reply to the connect request
    MELCloud.Status.ConnectRequest = false;
  } else if (AC.PrevConnected && MELCloud.Status.ConnectRequest && AC.Status.C9) {
    MELCloud.ConnectA2A();  // Reply to the connect request
    MELCloud.Status.ConnectRequest = false;
  } else if (MELCloud.Status.MELRequest1) {
    MELCloud.MELNegotiate1(AC.PrevConnected);  // Reply to the connect request
    MELCloud.Status.MELRequest1 = false;
    MELCloud.Status.ReplyNow = false;  // New session: drop any reply still waiting from the last one
  } else if (MELCloud.Status.MELRequest2) {
    MELCloud.MELNegotiate2();  // Reply to the connect request
    MELCloud.Status.MELRequest2 = false;
    MELCloud_Adapter_Connected = true;          // Mark as in use
  } else if (MELCloud.Status.MEL_HB_Request) {  // Reply to the MELCloud Heartbeat
    MELCloud.ReplyStatus(0x34);
    MELCloud.Status.MEL_HB_Request = false;
  }
}


void MQTTonDisconnect(void* response) {
  DEBUG_PRINTLN(F("MQTT Disconnect"));
}

bool IsSetpointTopic(const String& Topic) {
  return Topic == MQTTCommandZone1NoModeSetpoint || Topic == MQTTCommand2Zone1NoModeSetpoint || Topic == MQTTCommandZone1FlowSetpoint || Topic == MQTTCommand2Zone1FlowSetpoint
         || Topic == MQTTCommandZone2NoModeSetpoint || Topic == MQTTCommand2Zone2NoModeSetpoint || Topic == MQTTCommandZone2FlowSetpoint || Topic == MQTTCommand2Zone2FlowSetpoint
         || Topic == MQTTCommandHotwaterSetpoint || Topic == MQTTCommand2HotwaterSetpoint;
}

// True when the payload starts with a number, the same way toFloat() reads it. "nan" and "inf" are read as numbers by strtof(), so they are refused too
bool IsNumericPayload(const String& Payload) {
  char* End = nullptr;
  const float Value = strtof(Payload.c_str(), &End);
  return End != Payload.c_str() && isfinite(Value);
}

void MQTTonData(char* topic, byte* payload, unsigned int length) {
  payload[length] = 0;
  String Topic = topic;
  String Payload = (char*)payload;

  DEBUG_PRINT(F("\nReceived MQTT Message on topic: "));
  DEBUG_PRINT(Topic.c_str());
  DEBUG_PRINT(F(" with Payload: "));
  if ((Topic == MQTTCommandSystemWebPass) || (Topic == MQTTCommand2SystemWebPass)) {
    DEBUG_PRINTLN(F("********"));  // Never echo the web interface password to the debug port
  } else {
    DEBUG_PRINTLN(Payload.c_str());
  }

  // Temperature setpoints must be a number: toFloat() returns 0 for an empty or text payload (e.g. "unavailable"), which would be written as a 0C setpoint
  if (IsSetpointTopic(Topic) && !IsNumericPayload(Payload)) {
    DEBUG_PRINTLN(F("Setpoint rejected: must be a number"));
    return;
  }

  // Service Codes
  if ((Topic == MQTTCommandSystemService) || (Topic == MQTTCommand2SystemService)) {
    if (Payload.toInt() == 999) {
      DEBUG_PRINTLN(F("FTC Bridge Restart Request"));
      if (ShortCycleProtectionActive) {  // The user's Server Control Mode + prohibits are only held in memory during a lockout, a restart would leave the zones prohibited
        DEBUG_PRINTLN(F("Restart blocked during Short Cycle Lockout"));
        update_summary = "Restart blocked during Short Cycle Lockout - please try again later";
        UpdateReport();  // Send MQTT Status out
      } else {
#ifdef ESP8266
        ESP.reset();
#endif
#ifdef ESP32
        ESP.restart();
#endif
      }
    } else if (Payload.toInt() == 998) {
      DEBUG_PRINTLN(F("Disconnecting from FTC"));
      HeatPump.Disconnect();
    } else if (Payload.toInt() == 997) {
      DEBUG_PRINTLN(F("Ignoring Write Requests from MELCloud"));
      unitSettings.BlockWriteFromMELCloud = true;
      shouldSaveConfig = true;
      StatusReport();
    } else if (Payload.toInt() == 996) {
      DEBUG_PRINTLN(F("Allowing Write Requests from MELCloud"));
      unitSettings.BlockWriteFromMELCloud = false;
      shouldSaveConfig = true;
      StatusReport();
    } else if (Payload.toInt() == 995) {
      DEBUG_PRINTLN(F("Requested Bridge Firmware Update"));
      if (WiFi.RSSI() < -75) {
        update_summary = "Warning! WiFi signal weak";
        UpdateReport();  // Send MQTT Status out
      }
      if (NormalHWBoostOperating == 1) {  // Skip OTA updates when running Norm DHW or this status would be lost mid-run
        update_summary = "Update blocked during DHW Boost - please try again later";
        UpdateReport();                         // Send MQTT Status out
      } else if (ShortCycleProtectionActive) {  // As above, the lockout status would be lost and the zones left prohibited
        update_summary = "Update blocked during Short Cycle Lockout - please try again later";
        UpdateReport();  // Send MQTT Status out
      } else if (LatestFirmwareVersion == FirmwareVersion) {
        update_summary = "Already on the latest version";
        UpdateReport();  // Send MQTT Status out
      } else {
#ifdef ESP32  // Define the M5Stack AtomS3
        InstallOTAUpdates();
#endif
      }
    } else if (Payload.toInt() == 994) {
      DEBUG_PRINTLN(F("Requested Bridge Latest Firmware Available"));
      DEBUG_PRINTLN(F(": UNAVAILABLE"));
#ifdef ESP32  // Define the M5Stack AtomS3
      CheckForOTAUpdates();
#endif
    } else if (Payload.toInt() == 993) {
      DEBUG_PRINTLN(F("Requested FTC/AC Version Information"));
      if (HeatPump.PrevConnected) {
        HeatPump.GetFTCVersion();
      } else if (AC.PrevConnected) {
        AC.GetVersion(0xC9);
        AC.GetVersion(0xCD);
        AC.GetVersion(0xCE);
      }
    } else if (Payload.toInt() == 992) {
      DEBUG_PRINT(F("Short Cycle Protection: "));
      if (!unitSettings.shortcycleprotectionenabled) {
        DEBUG_PRINTLN(F("ENABLED"));
        unitSettings.shortcycleprotectionenabled = true;
        CompressorPeriodsChanged = true;  // Evaluate the last two compressor periods straight away
        SvcReply = 1;
      } else if (unitSettings.shortcycleprotectionenabled) {
        DEBUG_PRINTLN(F("DISABLED"));
        unitSettings.shortcycleprotectionenabled = false;
        shortcycleprotectionexit = true;
        SvcReply = 0;
      }
      SvcRequested = 992;
      shouldSaveConfig = true;
    } else if (Payload.toInt() == 990) {
      DEBUG_PRINTLN(F("Publishing learned compressor floor frequencies"));
      SvcRequested = 990;  // AdvancedTwoReport() publishes the table as LastSvcReply while this is the last code requested
      AdvancedTwoReport();
    } else if (Payload.toInt() == 991) {
      DEBUG_PRINTLN(F("Clearing learned compressor floor frequencies"));
      for (int i = 0; i < FLOOR_BUCKETS; i++) { FloorHz[i] = 0; }
      SaveFloorTable();
      AtFloorNow = false;
      FloorHzNow = 0;
      SvcReply = 1;
      SvcRequested = 991;
      ActiveControlReport();
    } else if (Payload.toInt() >= 880 && Payload.toInt() <= 900) {
      DEBUG_PRINT(F("SCP - Max Flow Overshoot Set: "));
      SvcReply = unitSettings.max_flow_overshoot = Payload.toInt() - 880;
      ModifyCompCurveState(1, true, 6, unitSettings.max_flow_overshoot);
      SvcRequested = Payload.toInt();
      DEBUG_PRINTLN(Payload.toInt());
      shouldSaveConfig = true;
    } else {
      HeatPump.WriteServiceCodeCMD(Payload.toInt());
      SvcRequested = Payload.toInt();
    }
  }

  // Curve or Temp Independent Thermostat Setting
  // Heating & Cooling Zone 1 Commands
  else if ((Topic == MQTTCommandZone1NoModeSetpoint) || (Topic == MQTTCommand2Zone1NoModeSetpoint)) {
    MQTTWriteReceived("MQTT Set Zone1 Temperature Setpoint", 6);
    HeatPump.SetZoneTempSetpoint(Payload.toFloat(), HeatPump.Status.HeatingControlModeZ1, ZONE1);
    HeatPump.Status.Zone1TemperatureSetpoint = Payload.toFloat();
  }
  // Flow Setpoint Commands
  // Heating & Cooling Zone 1 Commands
  else if ((Topic == MQTTCommandZone1FlowSetpoint) || (Topic == MQTTCommand2Zone1FlowSetpoint)) {
    MQTTWriteReceived("MQTT Set Zone1 Flow Setpoint", 6);
    HeatPump.SetFlowSetpoint(Payload.toFloat(), HeatPump.Status.HeatingControlModeZ1, ZONE1);
    FlowFollowingActive = false;
    Flow_Inc_Count = 0;  // A user setpoint replaces any following offset
    CurveLetdownActive = false;
    FollowOffset = 0;
    FlowTemp_Target = Payload.toFloat();  // ...and is the value restored after following
    write_thermostats();
    HeatPump.Status.Zone1FlowTemperatureSetpoint = Payload.toFloat();
  }

  // Thermostat Setpoint
  // Heating & Cooling Zone 2 Commands
  else if ((Topic == MQTTCommandZone2NoModeSetpoint) || (Topic == MQTTCommand2Zone2NoModeSetpoint)) {
    MQTTWriteReceived("MQTT Set Zone2 Temperature Setpoint", 6);
    HeatPump.SetZoneTempSetpoint(Payload.toFloat(), HeatPump.Status.HeatingControlModeZ2, ZONE2);
    HeatPump.Status.Zone2TemperatureSetpoint = Payload.toFloat();
  }
  // Flow Setpoint Commands
  // Heating & Cooling Zone 2 Commands
  else if ((Topic == MQTTCommandZone2FlowSetpoint) || (Topic == MQTTCommand2Zone2FlowSetpoint)) {
    MQTTWriteReceived("MQTT Set Zone2 Flow Setpoint", 6);
    HeatPump.SetFlowSetpoint(Payload.toFloat(), HeatPump.Status.HeatingControlModeZ2, ZONE2);
    FlowFollowingActive = false;
    write_thermostats();
    HeatPump.Status.Zone2FlowTemperatureSetpoint = Payload.toFloat();
  }

  // Prohibits for Server Control Mode
  else if ((Topic == MQTTCommandZone1ProhibitHeating) || (Topic == MQTTCommand2Zone1ProhibitHeating)) {
    MQTTWriteReceived("MQTT Zone 1 Prohibit Heating", 16);
    HeatPump.SetProhibits(TX_MESSAGE_SETTING_HEAT_Z1_INH_Flag, Payload.toInt());
    HeatPump.Status.ProhibitHeatingZ1 = dhw_svc_pre[2] = shortcycleprotection_svc_pre[2] = Payload.toInt();
  } else if ((Topic == MQTTCommandZone1ProhibitCooling) || (Topic == MQTTCommand2Zone1ProhibitCooling)) {
    MQTTWriteReceived("MQTT Zone 1 Prohibit Cooling", 16);
    HeatPump.SetProhibits(TX_MESSAGE_SETTING_COOL_Z1_INH_Flag, Payload.toInt());
    HeatPump.Status.ProhibitCoolingZ1 = dhw_svc_pre[3] = shortcycleprotection_svc_pre[3] = Payload.toInt();
  } else if ((Topic == MQTTCommandZone2ProhibitHeating) || (Topic == MQTTCommand2Zone2ProhibitHeating)) {
    MQTTWriteReceived("MQTT Zone 2 Prohibit Heating", 16);
    HeatPump.SetProhibits(TX_MESSAGE_SETTING_HEAT_Z2_INH_Flag, Payload.toInt());
    HeatPump.Status.ProhibitHeatingZ2 = dhw_svc_pre[4] = shortcycleprotection_svc_pre[4] = Payload.toInt();
  } else if ((Topic == MQTTCommandZone2ProhibitCooling) || (Topic == MQTTCommand2Zone2ProhibitCooling)) {
    MQTTWriteReceived("MQTT Zone 2 Prohibit Cooling", 16);
    HeatPump.SetProhibits(TX_MESSAGE_SETTING_COOL_Z2_INH_Flag, Payload.toInt());
    HeatPump.Status.ProhibitCoolingZ2 = dhw_svc_pre[5] = shortcycleprotection_svc_pre[5] = Payload.toInt();
  } else if ((Topic == MQTTCommandHotwaterProhibit) || (Topic == MQTTCommand2HotwaterProhibit)) {
    MQTTWriteReceived("MQTT DHW Prohibit", 16);
    HeatPump.SetProhibits(TX_MESSAGE_SETTING_DHW_INH_Flag, Payload.toInt());
    bool DHWReleased = (Payload.toInt() == 0 && HeatPump.Status.ProhibitDHW == 1);
    HeatPump.Status.ProhibitDHW = dhw_svc_pre[1] = shortcycleprotection_svc_pre[1] = Payload.toInt();  // Keep the boost + lockout saved copies current
    if (DHWReleased && ShortCycleProtectionActive) { ExitShortCycleLockout(true); }                    // 1 > 0 starts a DHW run (DHW takes priority), so the lockout has nothing left to do. Written after the DHW change, while Server Control Mode is still on
  }


  // Other Commands
  else if ((Topic == MQTTCommandHotwaterMode) || (Topic == MQTTCommand2HotwaterMode)) {
    MQTTWriteReceived("MQTT Set HW Mode", 15);
    HeatPump.SetDHWMode(&Payload);
    write_thermostats();
  } else if ((Topic == MQTTCommandHotwaterBoost) || (Topic == MQTTCommand2HotwaterBoost)) {
    MQTTWriteReceived("MQTT Set Forced DHW Boost", 16);
    HeatPump.ForceDHW(Payload.toInt());
    HeatPump.Status.HotWaterBoostActive = Payload.toInt();
  } else if ((Topic == MQTTCommandHotwaterNormalBoost) || (Topic == MQTTCommand2HotwaterNormalBoost)) {
    const bool BoostRequest = (Payload.toInt() == 1);
    if (BoostRequest == (NormalHWBoostOperating == 1)) { return; }  // Already in that state: a second ON would save the boost's own Server Control Mode as the user's, an OFF with no boost would restore an old one
    MQTTWriteReceived("MQTT Set Normal DHW Boost", 16);
    if (Payload.toInt() == 1) {                // Turn ON
      SaveDHWBoostState();                     // Record Server Control Mode + Prohibits to restore when the boost ends
      if (HeatPump.Status.ProhibitDHW == 0) {  // To boost, must be at transition of On > Off, so if current Prohibit Status if off first Enter SCM with Prohibit On to create a transition for a short interval
        HeatPump.SetSvrControlMode(Payload.toInt(), Payload.toInt(), HeatPump.Status.ProhibitHeatingZ1, HeatPump.Status.ProhibitCoolingZ1, HeatPump.Status.ProhibitHeatingZ2, HeatPump.Status.ProhibitCoolingZ2);
      }
      HeatPump.Status.ProhibitDHW = 1 - Payload.toInt();                                                                                                                                                                     // Hot Water Prohibit is Inverse of request (For Status Indication Only)
      HeatPump.Status.SvrControlMode = 1;                                                                                                                                                                                    // Server Control Mode Enables for this mode (For Status Indication Only)
      HeatPump.SetSvrControlMode(Payload.toInt(), HeatPump.Status.ProhibitDHW, HeatPump.Status.ProhibitHeatingZ1, HeatPump.Status.ProhibitCoolingZ1, HeatPump.Status.ProhibitHeatingZ2, HeatPump.Status.ProhibitCoolingZ2);  // Perform write to FTC
    } else if (Payload.toInt() == 0) {                                                                                                                                                                                       // Turn OFF
      RestoreDHWBoostState();                                                                                                                                                                                                // Restore Server Control Mode + Prohibits (left with the Short Cycle lockout if one is active)
    }
    NormalHWBoostOperating = Payload.toInt();  // Hot Water Boost Operating is Active/Inactive
  } else if ((Topic == MQTTCommandSystemHolidayMode) || (Topic == MQTTCommand2SystemHolidayMode)) {
    MQTTWriteReceived("MQTT Set Holiday Mode", 16);
    HeatPump.SetHolidayMode(Payload.toInt());
    HeatPump.Status.HolidayModeActive = Payload.toInt();
  } else if ((Topic == MQTTCommandHotwaterSetpoint) || (Topic == MQTTCommand2HotwaterSetpoint)) {
    MQTTWriteReceived("MQTT Set HW Setpoint", 6);
    HeatPump.SetHotWaterSetpoint(Payload.toFloat());
    write_thermostats();
    HeatPump.Status.HotWaterSetpoint = Payload.toFloat();
  } else if ((Topic == MQTTCommandZone1HeatingMode) || (Topic == MQTTCommand2Zone1HeatingMode)) {
    MQTTWriteReceived("MQTT Set Heating Mode Zone 1", 4);
    if (Payload == String("Heating Temperature")) {
      HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_ZONE_TEMP, SET_HEATING_CONTROL_MODE_Z1);
      HeatPump.Status.HeatingControlModeZ1 = HEATING_CONTROL_MODE_ZONE_TEMP;
      write_thermostats();
    } else if (Payload == String("Heating Flow")) {
      HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_FLOW_TEMP, SET_HEATING_CONTROL_MODE_Z1);
      HeatPump.Status.HeatingControlModeZ1 = HEATING_CONTROL_MODE_FLOW_TEMP;
      HeatPump.SetFlowSetpoint(HeatPump.Status.Zone1FlowTemperatureSetpoint, HeatPump.Status.HeatingControlModeZ1, ZONE1);
      if (unitSettings.z1_active) { ModifyCompCurveState(1, false, 1, 0); }
    } else if (Payload == String("Heating Compensation")) {
      HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_COMPENSATION, SET_HEATING_CONTROL_MODE_Z1);
      HeatPump.Status.HeatingControlModeZ1 = HEATING_CONTROL_MODE_COMPENSATION;
    } else if (Payload == String("Cooling Temperature")) {
      HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_COOL_ZONE_TEMP, SET_HEATING_CONTROL_MODE_Z1);
      HeatPump.Status.HeatingControlModeZ1 = HEATING_CONTROL_MODE_COOL_ZONE_TEMP;
      write_thermostats();
    } else if (Payload == String("Cooling Flow")) {
      HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_COOL_FLOW_TEMP, SET_HEATING_CONTROL_MODE_Z1);
      HeatPump.Status.HeatingControlModeZ1 = HEATING_CONTROL_MODE_COOL_FLOW_TEMP;
      if (unitSettings.z1_active) { ModifyCompCurveState(1, false, 1, 0); }
    } else if (Payload == String("Dry Up")) {
      HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_DRY_UP, SET_HEATING_CONTROL_MODE_Z1);
      HeatPump.Status.HeatingControlModeZ1 = HEATING_CONTROL_MODE_DRY_UP;
    } else if (Payload == String("Cool Compensation")) {
      HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_COOL_COMPENSATION, SET_HEATING_CONTROL_MODE_Z1);
      HeatPump.Status.HeatingControlModeZ1 = HEATING_CONTROL_MODE_COOL_COMPENSATION;
    }
  } else if ((Topic == MQTTCommandZone2HeatingMode) || (Topic == MQTTCommand2Zone2HeatingMode)) {
    MQTTWriteReceived("MQTT Set Heating Mode Zone 2", 4);
    if (Payload == String("Heating Temperature")) {
      HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_ZONE_TEMP, SET_HEATING_CONTROL_MODE_Z2);
      HeatPump.Status.HeatingControlModeZ2 = HEATING_CONTROL_MODE_ZONE_TEMP;
    } else if (Payload == String("Heating Flow")) {
      HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_FLOW_TEMP, SET_HEATING_CONTROL_MODE_Z2);
      HeatPump.Status.HeatingControlModeZ2 = HEATING_CONTROL_MODE_FLOW_TEMP;
      HeatPump.SetFlowSetpoint(HeatPump.Status.Zone2FlowTemperatureSetpoint, HeatPump.Status.HeatingControlModeZ2, ZONE2);
      if (unitSettings.z2_active) { ModifyCompCurveState(2, false, 1, 0); }
    } else if (Payload == String("Heating Compensation")) {
      HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_COMPENSATION, SET_HEATING_CONTROL_MODE_Z2);
      HeatPump.Status.HeatingControlModeZ2 = HEATING_CONTROL_MODE_COMPENSATION;
    } else if (Payload == String("Cooling Temperature")) {
      HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_COOL_ZONE_TEMP, SET_HEATING_CONTROL_MODE_Z2);
      HeatPump.Status.HeatingControlModeZ2 = HEATING_CONTROL_MODE_COOL_ZONE_TEMP;
    } else if (Payload == String("Cooling Flow")) {
      HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_COOL_FLOW_TEMP, SET_HEATING_CONTROL_MODE_Z2);
      HeatPump.Status.HeatingControlModeZ2 = HEATING_CONTROL_MODE_COOL_FLOW_TEMP;
      if (unitSettings.z2_active) { ModifyCompCurveState(2, false, 1, 0); }
    } else if (Payload == String("Dry Up")) {
      HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_DRY_UP, SET_HEATING_CONTROL_MODE_Z2);
      HeatPump.Status.HeatingControlModeZ2 = HEATING_CONTROL_MODE_DRY_UP;
    } else if (Payload == String("Cool Compensation")) {
      HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_COOL_COMPENSATION, SET_HEATING_CONTROL_MODE_Z2);
      HeatPump.Status.HeatingControlModeZ2 = HEATING_CONTROL_MODE_COOL_COMPENSATION;
    }
  } else if ((Topic == MQTTCommandZone1ClimateMode) || (Topic == MQTTCommand2Zone1ClimateMode)) {
    ZoneClimateMode(1, Payload);
  } else if ((Topic == MQTTCommandZone2ClimateMode) || (Topic == MQTTCommand2Zone2ClimateMode)) {
    ZoneClimateMode(2, Payload);
  } else if ((Topic == MQTTCommandSystemSvrMode) || (Topic == MQTTCommand2SystemSvrMode)) {
    MQTTWriteReceived("MQTT Server Control Mode", 17);
    HeatPump.SetSvrControlMode(Payload.toInt(), HeatPump.Status.ProhibitDHW, HeatPump.Status.ProhibitHeatingZ1, HeatPump.Status.ProhibitCoolingZ1, HeatPump.Status.ProhibitHeatingZ2, HeatPump.Status.ProhibitCoolingZ2);
    HeatPump.Status.SvrControlMode = Payload.toInt();
    SaveSCMIntent();
  } else if ((Topic == MQTTCommandSystemPower) || (Topic == MQTTCommand2SystemPower)) {
    MQTTWriteReceived("MQTT Set System Power Mode", 15);
    if (Payload == String("On")) {
      HeatPump.SetSystemPowerMode(SYSTEM_POWER_MODE_ON);
      HeatPump.Status.SystemPowerMode = SYSTEM_POWER_MODE_ON;
    } else if (Payload == String("Standby")) {
      HeatPump.SetSystemPowerMode(SYSTEM_POWER_MODE_STANDBY);
      HeatPump.Status.SystemPowerMode = SYSTEM_POWER_MODE_STANDBY;
    }
    write_thermostats();
  } else if ((Topic == MQTTCommandSystemUnitSize) || (Topic == MQTTCommand2SystemUnitSize)) {
    DEBUG_PRINTLN(F("MQTT Set Unit Size"));  // A bridge setting, so no MQTTWriteReceived(): with nothing to write to the FTC, WriteInProgress stayed set and held up the flow following
    unitSettings.UnitSize = Payload.toFloat();
    shouldSaveConfig = true;  // Write the data to JSON file so if device reboots it is saved
  } else if ((Topic == MQTTCommandSystemGlycol) || (Topic == MQTTCommand2SystemGlycol)) {
    DEBUG_PRINTLN(F("MQTT Set Glycol Strength"));  // A bridge setting, as above
    if (Payload == String("0%")) {
      unitSettings.GlycolStrength = 4.18;
    } else if (Payload == String("10%")) {
      unitSettings.GlycolStrength = 4.12;
    } else if (Payload == String("15%")) {
      unitSettings.GlycolStrength = 4.10;
    } else if (Payload == String("20%")) {
      unitSettings.GlycolStrength = 4.07;
    } else if (Payload == String("25%")) {
      unitSettings.GlycolStrength = 3.98;
    } else if (Payload == String("30%")) {
      unitSettings.GlycolStrength = 3.9;
    }
    shouldSaveConfig = true;  // Write the data to JSON file so if device reboots it is saved
  } else if ((Topic == MQTTCommandSystemWebPass) || (Topic == MQTTCommand2SystemWebPass)) {
    DEBUG_PRINTLN(F("MQTT Set Web Interface Password"));
    if (Payload.length() == 0) {  // Empty input disables the web interface login
      DEBUG_PRINTLN(F("Web Interface Password disabled"));
      unitSettings.WebAuthEnabled = false;
      unitSettings.WebPassword[0] = 0;
      ApplyWebPortalAuth();     // Takes effect on the next web request, no restart needed
      shouldSaveConfig = true;  // Write the data to JSON file so if device reboots it is saved
    } else if (IsValidWebPassword(Payload)) {
      strcpy(unitSettings.WebPassword, Payload.c_str());
      unitSettings.WebAuthEnabled = true;  // Setting a password turns the login (back) on
      ApplyWebPortalAuth();                // Takes effect on the next web request, no restart needed
      shouldSaveConfig = true;             // Write the data to JSON file so if device reboots it is saved
    } else {
      DEBUG_PRINTLN(F("Web Interface Password rejected: must be 4 to 32 printable ASCII characters"));
    }
  } else if ((Topic == MQTTCommandSystemCompCurve) || (Topic == MQTTCommand2SystemCompCurve)) {
    DEBUG_PRINTLN(F("MQTT Set Comp Curve"));  // A bridge setting, as above. If the new curve does write, WriteStateMachine() sets WriteInProgress when it is sent
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, Payload);
    if (error) {
      DEBUG_PRINT("1 Failed to read: ");
      DEBUG_PRINTLN(error.c_str());
      if (Payload == String("ERASE")) {
        DEBUG_PRINTLN("Erasing Comp Curve");
        unitSettings.CompCurve = "{}";
        shouldSaveConfig = true;
      }  // Method to erase the onboard document for recovery
    } else {

      // Method is to check if JSON key exists, then if not NULL then read it - this allows for some variables to be posted in JSON but not others depending on the request type

      // Base Curve (String)
      JsonVariant baseVariant = doc["base"];
      if (!baseVariant.isNull()) {                                                               // Check if the key exists AND if its value is not explicitly 'null'
        JsonDocument local_stored_doc;                                                           // Variable for the locally decoded JSON
        DeserializationError error = deserializeJson(local_stored_doc, unitSettings.CompCurve);  // Unpack the local stored JSON document
        if (error) {
          DEBUG_PRINT("2 Failed to read: ");
          DEBUG_PRINTLN(error.c_str());
        } else {
          local_stored_doc["base"] = baseVariant;  // Load the new Base into the correct area of the locally stored file
          local_stored_doc.shrinkToFit();
          serializeJson(local_stored_doc, unitSettings.CompCurve);  // Repack the JSON
          shouldSaveConfig = true;                                  // Write the data to onboard JSON file so if device reboots it is saved
        }
      }


      // Activation Of Mode per Zone (Bool)
      if (doc["zone1"]["active"].is<bool>()) {
        bool wc_z1_active = doc["zone1"]["active"];
        if (!unitSettings.z1_active && wc_z1_active) {                                                         // On transition from Inactive > Active
          if (HeatPump.Status.HeatCool == 0 && HeatPump.Status.HeatingControlModeZ1 != 1) {                    // Check if not already in Heating Mode Fixed Flow Mode
            HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_FLOW_TEMP, SET_HEATING_CONTROL_MODE_Z1);       // Swap to Fixed Flow for Onboard WC to input the flow temperature
            HeatPump.Status.HeatingControlModeZ1 = HEATING_CONTROL_MODE_FLOW_TEMP;                             // Optimistic Write
          } else if (HeatPump.Status.HeatCool == 1 && HeatPump.Status.HeatingControlModeZ1 != 4) {             // Check if not already in Cooling Mode Fixed Flow Mode
            HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_COOL_FLOW_TEMP, SET_HEATING_CONTROL_MODE_Z1);  // Swap to Fixed Flow for Onboard WC to input the flow temperature
            HeatPump.Status.HeatingControlModeZ1 = HEATING_CONTROL_MODE_COOL_FLOW_TEMP;                        // Optimistic Write
          }
        }
        ModifyCompCurveState(1, wc_z1_active, 1, 0);  // State Save
      }
      // Room Influence is Enabled/Disabled
      if (doc["zone1"]["room_influence_active"].is<bool>()) {
        unitSettings.z1_room_influence_active = doc["zone1"]["room_influence_active"];
        ModifyCompCurveState(1, unitSettings.z1_room_influence_active, 8, 0);  // State Save
      }
      if (doc["zone1"]["use_local_tsensor"].is<bool>()) {
        unitSettings.z1_use_local_sensor = doc["zone1"]["use_local_tsensor"];
        ModifyCompCurveState(1, unitSettings.z1_use_local_sensor, 9, 0);  // State Save
      }

      if (doc["zone2"]["active"].is<bool>()) {
        bool wc_z2_active = doc["zone2"]["active"];
        if (!unitSettings.z2_active && wc_z2_active) {                                                         // On transition from Inactive > Active
          if (HeatPump.Status.HeatCool == 0 && HeatPump.Status.HeatingControlModeZ2 != 1) {                    // Check if not already in Fixed Flow Mode
            HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_FLOW_TEMP, SET_HEATING_CONTROL_MODE_Z2);       // Swap to Fixed Flow for Onboard WC to input the flow temperature
            HeatPump.Status.HeatingControlModeZ2 = HEATING_CONTROL_MODE_FLOW_TEMP;                             // Optimistic Write
          } else if (HeatPump.Status.HeatCool == 1 && HeatPump.Status.HeatingControlModeZ2 != 4) {             // Check if not already in Cooling Mode Fixed Flow Mode
            HeatPump.SetHeatingControlMode(HEATING_CONTROL_MODE_COOL_FLOW_TEMP, SET_HEATING_CONTROL_MODE_Z2);  // Swap to Fixed Flow for Onboard WC to input the flow temperature
            HeatPump.Status.HeatingControlModeZ2 = HEATING_CONTROL_MODE_COOL_FLOW_TEMP;                        // Optimistic Write
          }
        }
        ModifyCompCurveState(2, wc_z2_active, 1, 0);  // State Save
      }
      // Room Influence is Enabled/Disabled
      if (doc["zone2"]["room_influence_active"].is<bool>()) {
        unitSettings.z2_room_influence_active = doc["zone2"]["room_influence_active"];
        ModifyCompCurveState(2, unitSettings.z2_room_influence_active, 8, 0);  // State Save
      }
      if (doc["zone2"]["use_local_tsensor"].is<bool>()) {
        unitSettings.z2_use_local_sensor = doc["zone2"]["use_local_tsensor"];
        ModifyCompCurveState(2, unitSettings.z2_use_local_sensor, 9, 0);  // State Save
      }

      // Local or Remote Outdoor Temperature Measurement (Bool)
      if (doc["use_local_outdoor"].is<bool>()) {
        unitSettings.use_local_outdoor = doc["use_local_outdoor"];
        ModifyCompCurveState(1, unitSettings.use_local_outdoor, 5, 0);  // State Save
      }

      // Flow Overshooting (Short Cycle Protection)
      if (doc["max_flow_overshoot"].is<float>()) {
        unitSettings.max_flow_overshoot = doc["max_flow_overshoot"];
        ModifyCompCurveState(1, true, 6, unitSettings.max_flow_overshoot);
      }

      // Floor Allowance (Floor-aware Anti-Stop Following, C above the curve while at the floor frequency, 0 = off)
      if (doc["floor_allowance"].is<float>()) {
        unitSettings.floor_allowance = constrain((float)doc["floor_allowance"], 0.0f, 15.0f);
        ModifyCompCurveState(1, true, 10, unitSettings.floor_allowance);
      }
      // Room Stop Hysteresis (ends a floor-allowance run once room >= room setpoint + this)
      if (doc["room_stop_hyst"].is<float>()) {
        unitSettings.room_stop_hyst = constrain((float)doc["room_stop_hyst"], 0.0f, 3.0f);
        ModifyCompCurveState(1, true, 11, unitSettings.room_stop_hyst);
      }

      // Fixed Lockout Duration (Short Cycle Protection)
      if (doc["fixedlockoutduration"].is<float>()) {
        unitSettings.fixedlockoutduration = doc["fixedlockoutduration"];
        ModifyCompCurveState(1, true, 7, unitSettings.fixedlockoutduration);
      }

      // Adjustments Pre or Post WC Calculation (Float)
      if (doc["zone1"]["manual_offset"].is<float>()) {
        unitSettings.z1_manual_offset = doc["zone1"]["manual_offset"];
        ModifyCompCurveState(1, true, 2, unitSettings.z1_manual_offset);
      }  // Post Calcuation Zone1 Manual +/- Offset
      if (doc["zone1"]["temp_offset"].is<float>()) {
        unitSettings.z1_temp_offset = doc["zone1"]["temp_offset"];
        ModifyCompCurveState(1, true, 3, unitSettings.z1_temp_offset);
      }  // Post Calcuation Zone1 Temperature (e.g. Solar Gain) +/- Offset
      if (doc["zone1"]["wind_offset"].is<float>()) {
        unitSettings.z1_wind_offset = doc["zone1"]["wind_offset"];
        ModifyCompCurveState(1, true, 4, unitSettings.z1_wind_offset);
      }  // Post Calcuation Zone1 Wind Factor +/- Offset
      if (doc["zone1"]["room_setpoint"].is<float>()) {
        unitSettings.z1_room_setpoint = doc["zone1"]["room_setpoint"];
      }  // Room Influence Temperature Setpoint
      if (doc["zone1"]["room_temperature"].is<float>()) {
        unitSettings.z1_room_temperature = doc["zone1"]["room_temperature"];
      }  // Room Influence Temperature Sensor
      if (doc["zone2"]["manual_offset"].is<float>()) {
        unitSettings.z2_manual_offset = doc["zone2"]["manual_offset"];
        ModifyCompCurveState(2, true, 2, unitSettings.z2_manual_offset);
      }  // Post Calcuation Zone2 Manual +/- Offset
      if (doc["zone2"]["temp_offset"].is<float>()) {
        unitSettings.z2_temp_offset = doc["zone2"]["temp_offset"];
        ModifyCompCurveState(2, true, 3, unitSettings.z2_temp_offset);
      }  // Post Calcuation Zone2 Temperature (e.g. Solar Gain) +/- Offset
      if (doc["zone2"]["wind_offset"].is<float>()) {
        unitSettings.z2_wind_offset = doc["zone2"]["wind_offset"];
        ModifyCompCurveState(2, true, 4, unitSettings.z2_wind_offset);
      }  // Post Calcuation Zone2 Wind Factor +/- Offset
      if (doc["zone2"]["room_setpoint"].is<float>()) {
        unitSettings.z2_room_setpoint = doc["zone2"]["room_setpoint"];
      }  // Room Influence Temperature Setpoint
      if (doc["zone2"]["room_temperature"].is<float>()) {
        unitSettings.z2_room_temperature = doc["zone2"]["room_temperature"];
      }  // Room Influence Temperature Sensor


      if (doc["cloud_outdoor"].is<float>()) {  // Temperature Provided by a remote or cloud source when use_local_outdoor = False
        unitSettings.cloud_outdoor = doc["cloud_outdoor"];
        unitSettings.cloud_outdoor_valid = true;  // Not saved: after a reboot the local sensor is used until the next value arrives
      }


      FlowFollowingActive = false;
      CalculateCompCurve();  // Recalculate after modification
    }
  } else if ((Topic == MQTTCommandSystemActvCtrl) || (Topic == MQTTCommand2SystemActvCtrl)) {
    DEBUG_PRINTLN(F("MQTT Set Active Control"));  // A bridge setting, as above
    if (Payload.toInt() == 1) {
      unitSettings.shortcycleprotectionenabled = true;
      CompressorPeriodsChanged = true;  // Evaluate the last two compressor periods straight away
    } else if (Payload.toInt() == 0) {
      unitSettings.shortcycleprotectionenabled = false;
      shortcycleprotectionexit = true;
    }
    shouldSaveConfig = true;  // Write the data to onboard JSON file so if device reboots it is saved
    ActiveControlReport();
  } else if ((Topic == MQTTCommandSystemCompCapLimit) || (Topic == MQTTCommand2SystemCompCapLimit)) {
    // The limit only works on FTC6 or higher while the System Operation Mode is Heating or Cooling. Home Assistant has the same interlock, this covers commands sent directly over MQTT
    if (HeatPump.Status.FTCVersion < FTC6) {
      DEBUG_PRINTLN(F("Compressor Capacity Limit rejected: needs FTC6 or higher and applies once Heating or Cooling is running"));
    } else if (Payload.length() > 0 && isDigit(Payload[0])) {  // 0% stops the compressor, and toFloat() returns 0 for an empty or text payload, so anything that is not a number is ignored
      MQTTWriteReceived("MQTT Set Compressor Capacity Limit", 16);
      float Request = constrain(Payload.toFloat(), 0.0f, 100.0f);
      int Limit = ((int)Request / 10) * 10;           // 10% steps, rounded down
      if (Request > 0 && Limit == 0) { Limit = 10; }  // Only an exact 0 stops the compressor
      HeatPump.SetCompressorCapacity(Limit);
      HeatPump.Status.CapacityLimit = Limit;
    } else {
      DEBUG_PRINTLN(F("Compressor Capacity Limit rejected: must be 0 to 100"));
    }
  }
  // Air to Air Commands
  else if ((Topic == MQTTCommandAC) || (Topic == MQTTCommand2AC)) {
    MQTTWriteReceived("MQTT AC Command JSON", 6);
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, Payload);
    if (error) {
      DEBUG_PRINT("Failed to read file: ");
      DEBUG_PRINTLN(error.c_str());
    } else {
      // Air to Air (AC) Commands
      ACWriteInProgress = true;

      if (doc["systempower"].is<bool>()) {
        DEBUG_PRINTLN("SetPower");
        bool systempower = doc["systempower"];
        AC.SetSystemPowerMode(systempower);
        AC.Status.SystemPowerMode = systempower ? 0x01 : 0x00;  // Optimistic HA
        AC.Status.PendingPower = AC.Status.SystemPowerMode;
        AC.Status.PendingPowerUntil = millis() + AC_PENDING_HOLD_MS;
      }
      if (doc["SetMode"].is<const char*>()) {
        DEBUG_PRINTLN("SetMode");
        if (doc["SetMode"] == "off") {  // HA "off" mode = system power off; the unit's mode register is untouched
          AC.SetSystemPowerMode(false);
          AC.Status.SystemPowerMode = 0x00;  // Optimistic HA
          AC.Status.PendingPower = 0x00;
          AC.Status.PendingPowerUntil = millis() + AC_PENDING_HOLD_MS;
        } else {
          if (AC.Status.SystemPowerMode == 0x00) {  // Selecting a mode while off powers the unit on (HA climate semantic)
            AC.SetSystemPowerMode(true);
            AC.Status.SystemPowerMode = 0x01;  // Optimistic HA
            AC.Status.PendingPower = 0x01;
            AC.Status.PendingPowerUntil = millis() + AC_PENDING_HOLD_MS;
          }
          AC.SetMode(doc["SetMode"]);
          AC.Status.PendingMode = AC.MODE[AC.lookupByteMapIndex(AC.MODE_MAP, 5, doc["SetMode"])];
          AC.Status.Buffer04 = AC.Status.isee ? AC.Status.PendingMode + 0x08 : AC.Status.PendingMode;  // Optimistic HA (keep the i-See offset the report decode expects)
          AC.Status.PendingModeUntil = millis() + AC_PENDING_HOLD_MS;
        }
      }
      if (doc["SetFanSpeed"].is<const char*>()) {
        DEBUG_PRINTLN("SetFan");
        AC.SetFanSpeed(doc["SetFanSpeed"]);
        AC.Status.fan = AC.FAN[AC.lookupByteMapIndex(AC.FAN_MAP, 6, doc["SetFanSpeed"])];  // Optimistic HA
        AC.Status.PendingFan = AC.Status.fan;
        AC.Status.PendingFanUntil = millis() + AC_PENDING_HOLD_MS;
      }
      if (doc["SetVane"].is<const char*>()) {
        DEBUG_PRINTLN("SetVane");
        AC.SetVane(doc["SetVane"]);
        AC.Status.vane = AC.VANE[AC.lookupByteMapIndex(AC.VANE_MAP, 7, doc["SetVane"])];  // Optimistic HA
        AC.Status.PendingVane = AC.Status.vane;
        AC.Status.PendingVaneUntil = millis() + AC_PENDING_HOLD_MS;
      }
      if (doc["SetWideVane"].is<const char*>()) {
        DEBUG_PRINTLN("SetWideVane");
        AC.SetWideVane(doc["SetWideVane"]);
        AC.Status.wideVane = AC.WIDEVANE[AC.lookupByteMapIndex(AC.WIDEVANE_MAP, 7, doc["SetWideVane"])];  // Optimistic HA
        AC.Status.PendingWideVane = AC.Status.wideVane;
        AC.Status.PendingWideVaneUntil = millis() + AC_PENDING_HOLD_MS;
      }
      if (doc["SetTempSetpoint"].is<float>()) {
        DEBUG_PRINTLN("SetTempSetpoint");
        AC.SetTempSetpoint(doc["SetTempSetpoint"], AC.Status.tempMode);

        // Optimistic HA
        if (!AC.Status.tempMode) {
          AC.Status.Temperature = AC.LegacySetpointIndex(doc["SetTempSetpoint"].as<float>());  // Same rounding and limits as the value written
        } else {
          AC.Status.Temperature = doc["SetTempSetpoint"].as<float>();
        }
        AC.Status.PendingTemperature = AC.Status.Temperature;
        AC.Status.PendingTempUntil = millis() + AC_PENDING_HOLD_MS;
      }
      if (doc["SetRemoteTemp"].is<float>()) {
        DEBUG_PRINTLN("SetRemoteTemp");
        AC.SetRemoteTemp(doc["SetRemoteTemp"]);
        unitSettings.ac_remote_room_temp = doc["SetRemoteTemp"];  // Optimistic HA
      }
      if (doc["RemoteTempOn"].is<bool>()) {
        DEBUG_PRINTLN("RemoteTempOn");
        unitSettings.RemoteTempOn = doc["RemoteTempOn"];
        if (!unitSettings.RemoteTempOn) {
          AC.SetRemoteTemp(0);  // 0 = Off
        } else {
          AC.SetRemoteTemp(18);  // 18 = Inputting starting figure of 18C
        }
        shouldSaveConfig = true;
      }

      PublishAllACReports();
    }
  }
}


// System Operation Mode as published to HA, with the defrost override applied.
// Shared by every report a climate entity reads, so all agree on the same value.
const char* SystemOperationModeText(void) {
  if (HeatPump.Status.Defrost == 2) {
    return "Defrosting";
  }
  return SystemOperationModeString[HeatPump.Status.SystemOperationMode];
}

void Zone1Report(void) {
  JsonDocument doc;
  char Buffer[512];

  doc[F("Temperature")] = HeatPump.Status.Zone1Temperature;
  doc[F("Setpoint")] = HeatPump.Status.Zone1TemperatureSetpoint;
  doc[F("HeatingControlMode")] = HeatingControlModeString[HeatPump.Status.HeatingControlModeZ1];
  doc[F("FSP")] = round2(HeatPump.Status.Zone1FlowTemperatureSetpoint);
  if ((!HeatPump.Status.Has2Zone) && (HeatPump.Status.SystemOperationMode == 2 || HeatPump.Status.SystemOperationMode == 3 || HeatPump.Status.SystemOperationMode == 7)) {
    doc[F("TwoZone_Z1Working")] = 1;
  } else {
    doc[F("TwoZone_Z1Working")] = HeatPump.Status.TwoZone_Z1Working;
  }
  doc[F("ProhibitHeating")] = HeatPump.Status.ProhibitHeatingZ1;
  doc[F("ProhibitCooling")] = HeatPump.Status.ProhibitCoolingZ1;
  doc[F("FlowTemp")] = HeatPump.Status.Zone1FlowTemperature;
  doc[F("ReturnTemp")] = HeatPump.Status.Zone1ReturnTemperature;
  doc[F("InputType")] = ThermostatString[HeatPump.Status.ThermostatZ1];
  doc[F("SystemOperationMode")] = SystemOperationModeString[HeatPump.Status.SystemOperationMode];  // For Zone 1 climate entities: the mode the FTC is running, not overridden by defrost (#88)
  doc[F("Defrost")] = DefrostModeString[HeatPump.Status.Defrost];                                  // Defrosting is shown only on the climate entity that was operating
  doc[F("SystemPower")] = SystemPowerModeString[HeatPump.Status.SystemPowerMode];                  // Standby shows the climate action as Off
  doc[F("OpMode")] = HPControlModeString[HeatPump.Status.HeatCool];
  doc[F("HB_ID")] = Heart_Value;

  serializeJson(doc, Buffer);

  MQTTClient1.publish(MQTT_STATUS_ZONE1.c_str(), Buffer, false);
  MQTTClient2.publish(MQTT_2_STATUS_ZONE1.c_str(), Buffer, false);
}

void Zone2Report(void) {
  JsonDocument doc;
  char Buffer[512];

  doc[F("Temperature")] = HeatPump.Status.Zone2Temperature;
  doc[F("Setpoint")] = HeatPump.Status.Zone2TemperatureSetpoint;
  doc[F("HeatingControlMode")] = HeatingControlModeString[HeatPump.Status.HeatingControlModeZ2];
  doc[F("FSP")] = round2(HeatPump.Status.Zone2FlowTemperatureSetpoint);
  doc[F("TwoZone_Z2Working")] = HeatPump.Status.TwoZone_Z2Working;
  doc[F("ProhibitHeating")] = HeatPump.Status.ProhibitHeatingZ2;
  doc[F("ProhibitCooling")] = HeatPump.Status.ProhibitCoolingZ2;
  doc[F("FlowTemp")] = HeatPump.Status.Zone2FlowTemperature;
  doc[F("ReturnTemp")] = HeatPump.Status.Zone2ReturnTemperature;
  doc[F("InputType")] = ThermostatString[HeatPump.Status.ThermostatZ2];
  doc[F("SystemOperationMode")] = SystemOperationModeString[HeatPump.Status.SystemOperationMode];  // For Zone 2 climate entities: the mode the FTC is running, not overridden by defrost (#88)
  doc[F("Defrost")] = DefrostModeString[HeatPump.Status.Defrost];                                  // Defrosting is shown only on the climate entity that was operating
  doc[F("SystemPower")] = SystemPowerModeString[HeatPump.Status.SystemPowerMode];                  // Standby shows the climate action as Off
  doc[F("OpMode")] = HPControlModeString[HeatPump.Status.HeatCool];
  doc[F("HB_ID")] = Heart_Value;

  serializeJson(doc, Buffer);
  MQTTClient1.publish(MQTT_STATUS_ZONE2.c_str(), Buffer, false);
  MQTTClient2.publish(MQTT_2_STATUS_ZONE2.c_str(), Buffer, false);
}

void HotWaterReport(void) {
  JsonDocument doc;
  char Buffer[1024];

  doc[F("Temperature")] = HeatPump.Status.HotWaterTemperature;
  doc[F("TempTHW5A")] = HeatPump.Status.HotWaterTemperatureTHW5A;
  doc[F("Setpoint")] = HeatPump.Status.HotWaterSetpoint;
  doc[F("HotWaterBoostActive")] = HeatPump.Status.HotWaterBoostActive;
  doc[F("HotWaterEcoBoostActive")] = NormalHWBoostOperating;
  doc[F("ProhibitDHW")] = HeatPump.Status.ProhibitDHW;
  doc[F("DHWActive")] = HeatPump.Status.DHWActive;
  doc[F("HotWaterControlMode")] = HotWaterControlModeString[HeatPump.Status.HotWaterControlMode];
  doc[F("LegionellaSetpoint")] = HeatPump.Status.LegionellaSetpoint;
  doc[F("HotWaterMaxTDrop")] = HeatPump.Status.HotWaterMaximumTempDrop;
  doc[F("HotWaterPhase")] = DHWPhaseString[HeatPump.Status.DHWHeatSourcePhase];
  doc[F("SystemOperationMode")] = SystemOperationModeString[HeatPump.Status.SystemOperationMode];  // For the DHW climate entity: the mode the FTC is running, not overridden by defrost (#88)
  doc[F("Defrost")] = DefrostModeString[HeatPump.Status.Defrost];                                  // Defrosting is shown only on the climate entity that was operating
  doc[F("SystemPower")] = SystemPowerModeString[HeatPump.Status.SystemPowerMode];                  // Standby shows the climate action as Off
  doc[F("HB_ID")] = Heart_Value;

  serializeJson(doc, Buffer);
  MQTTClient1.publish(MQTT_STATUS_HOTWATER.c_str(), Buffer, false);
  MQTTClient2.publish(MQTT_2_STATUS_HOTWATER.c_str(), Buffer, false);
}

void SystemReport(void) {
  JsonDocument doc;
  char Buffer[2048];

  double EstInputPower = 0;
  double OutputPower = 0;
  float HeatOutputPower = 0;
  float HeatingOutputPower = 0;
  float DHWOutputPower = 0;
  float CoolOutputPower = 0;
  float EstCoolingInputPower = 0;
  float EstHeatingInputPower = 0;
  float EstDHWInputPower = 0;
  float Min_Input_Power = 0;
  float Max_Input_Power = 0;
  float Outside_Air_Temp = 0;

  bool DHW_Mode = false;
  bool Non_HP_Mode = false;
  float UnitSizeFactor = 1.1;  // As 8.5kW, the default Unit Size. Used if the size set over MQTT is not one of those below
  float Instant_CoP;
  int CompressorFrequency;
  const bool CascadeMaster = HeatPump.Status.HasCascade && HeatPump.Status.IsCascadeMaster;  // Master FTC: no outdoor unit of its own, InputPower reads 0

  // Energy meters (SW3-4 electric, SW3-8 heat): the FTC then reports InputPower / OutputPower in meter units (Wh, scale not yet confirmed)
  // instead of whole kW. Until the conversion is known, those raw values are NOT used in any calculation: the onboard estimates are used
  // unclamped, and the raw values are only published (InputPower / HeaterPower) for analysis.
  const bool MeteredInput = HeatPump.Status.HasElectricMeter;
  const bool MeteredOutput = HeatPump.Status.HasHeatMeter;

  if (CascadeMaster) {
    CompressorFrequency = HeatPump.Status.Compressor1Freq + HeatPump.Status.Compressor2Freq + HeatPump.Status.Compressor3Freq + HeatPump.Status.Compressor4Freq;
  } else {
    CompressorFrequency = HeatPump.Status.CompressorFrequency;
  }



  // Unit Size Factoring
  if (unitSettings.UnitSize == 4.0) {
    UnitSizeFactor = 0.4;
  } else if (unitSettings.UnitSize == 5.0) {
    UnitSizeFactor = 0.6;
  } else if (unitSettings.UnitSize == 7.5 || unitSettings.UnitSize == 6.0) {
    UnitSizeFactor = 0.95;
  } else if (unitSettings.UnitSize == 8.5f || unitSettings.UnitSize == 11.2f) {
    UnitSizeFactor = 1.1;
  } else if (unitSettings.UnitSize == 8.0) {
    UnitSizeFactor = 1.3;
  } else if (unitSettings.UnitSize == 10.0) {
    UnitSizeFactor = 1.5;
  } else if ((unitSettings.UnitSize == 12.0) || (unitSettings.UnitSize == 14.0)) {
    UnitSizeFactor = 1.7;
  } else if (unitSettings.UnitSize == 23.0) {
    UnitSizeFactor = 2.0;
  }

  if (HeatPump.Status.InputPower < 2) {  // To account for FTC's onboard estimation and limit the input power range
    Max_Input_Power = 2;
  } else {
    Min_Input_Power = HeatPump.Status.InputPower;
    Max_Input_Power = HeatPump.Status.InputPower + 1;
  }

  if (HeatPump.Status.ThreeWayValve == 1 || HeatPump.Status.SystemOperationMode == 1 || HeatPump.Status.SystemOperationMode == 6) { DHW_Mode = true; }

  float x = 0.0f;
  if (CompressorFrequency > 0) {
    float baseRunOverhead = 0.15f * UnitSizeFactor;   // Start with a fixed physical overhead (e.g., 150W scaled by unit size)
    if (HeatPump.Status.HeatCool == 0 || DHW_Mode) {  // Dynamic heating calculation
      float dynamicFactor = (((((float)CompressorFrequency * 2) * ((float)HeatPump.Status.HeaterOutputFlowTemperature * 0.8)) / 1000) / 2) * UnitSizeFactor;
      x = baseRunOverhead + dynamicFactor;
    } else if (HeatPump.Status.HeatCool == 1) {  // Dynamic cooling calculation
      float tempDifference = 20.25f - (float)HeatPump.Status.HeaterOutputFlowTemperature;
      if (tempDifference < 1.0f) {
        tempDifference = 1.0f;
      }
      float coolingTempFactor = tempDifference * 4.2f;
      float dynamicFactor = (((((float)CompressorFrequency * 2) * coolingTempFactor) / 1000) / 2) * UnitSizeFactor;
      x = baseRunOverhead + dynamicFactor;
    }
  } else {
    x = 0.015f * UnitSizeFactor;  // Compressor is off. (Note: Standby heater/controller draw is usually ~15W-40W, which you can optionally set here)
  }

  EstInputPower = x;
  if (!CascadeMaster && !MeteredInput) {  // Single unit or cascade slave: keep the estimate inside the FTC's own reading band (whole kW). Master: InputPower is 0. Electric meter: InputPower is not kW, so no clamp
    if (EstInputPower < Min_Input_Power) { EstInputPower = Min_Input_Power; }
    if (EstInputPower > Max_Input_Power) { EstInputPower = Max_Input_Power; }
  }
  OutputPower = (((float)HeatPump.Status.PrimaryFlowRate / 60) * (float)HeatPump.Status.HeaterDeltaT * unitSettings.GlycolStrength);  // Approx Heat Capacity of Fluid in Use (Carnot Power then 8% removed for losses)


  if (HeatPump.Status.ImmersionActive == 1 || HeatPump.Status.Booster1Active == 1 || HeatPump.Status.Booster2Active == 1) {  // Account for Immersion or Booster Instead of HP
    Non_HP_Mode = true;
    if (CompressorFrequency == 0) {                                                                                            // Heater-only running (no compressor): the estimate above is only standby draw, and an immersion is not seen by the primary loop deltaT
      if (!MeteredInput && HeatPump.Status.InputPower > 0) { EstInputPower = HeatPump.Status.InputPower; }                     // Uses Booster/Immersion Size in MRC (kW only, not with a meter fitted)
      if (!MeteredOutput && HeatPump.Status.OutputPower > 0) { OutputPower = HeatOutputPower = HeatPump.Status.OutputPower; }  // Resistive heater: output follows the FTC reported heater power (kW only)
    } else {                                                                                                                   // Compressor running with Booster assist
      if (EstInputPower == 0 && !MeteredInput) { EstInputPower = HeatPump.Status.InputPower; }                                 // Uses Booster/Immersion Size in MRC (kW only)
      if (OutputPower == 0 && !MeteredOutput) { OutputPower = HeatOutputPower = HeatPump.Status.OutputPower; }                 // (kW only)
    }
  }

  if (HeatPump.Status.SystemOperationMode > 0 || CompressorFrequency > 0) {  // Pump Operating
    if (OutputPower <= 0) {                                                  // Cooling or Defrosting Mode
      if (HeatPump.Status.Defrost != 0) {                                    // If Defrosting Mode
        EstHeatingInputPower = EstInputPower;                                // Input Power attributed to Heating & Cooling
        HeatingOutputPower = HeatOutputPower = OutputPower;                  // Heating is Negative (Extracting heat to defrost)
        CoolOutputPower = fabsf(OutputPower);                                // Defrosting is also cooling
      }                                                                      //
      else if (DHW_Mode) {                                                   // Not defrosting, hot water mode
        EstDHWInputPower = EstInputPower;                                    //
        DHWOutputPower = HeatOutputPower = OutputPower;                      // DHW Output Power is Negative or 0 (could be due to immersion)
      } else {                                                               // Heating/Cooling Mode
        if (HeatPump.Status.HeatCool == 0) {                                 // Heating Operating Mode (Should not be triggered)
          EstHeatingInputPower = EstInputPower;                              // Input Power attribution to Heating
          HeatingOutputPower = HeatOutputPower = OutputPower;                //
        } else if (HeatPump.Status.HeatCool == 1) {                          // Cooling Operation Mode
          EstCoolingInputPower = EstInputPower;                              // Input Power attribution to Cooling
          HeatingOutputPower = HeatOutputPower = 0;                          // Heating is 0
          CoolOutputPower = fabsf(OutputPower);                              // Make Cooling Positive Output Power
        }                                                                    //
      }                                                                      //
    } else if (OutputPower > 0) {                                            // Heating by HP
      if (DHW_Mode) {                                                        // DHW Operation Mode via HP
        EstDHWInputPower = EstInputPower;                                    //
        DHWOutputPower = HeatOutputPower = OutputPower;                      //
      } else {                                                               // Heating Operation Mode via HP
        EstHeatingInputPower = EstInputPower;                                //
        HeatingOutputPower = HeatOutputPower = OutputPower;                  //
      }                                                                      // Heating Modes
    } else if (OutputPower == 0 && Non_HP_Mode) {                            // Boosters or Immersion
      if (DHW_Mode) {                                                        // DHW Operation Mode
        EstDHWInputPower = EstInputPower;                                    //
        DHWOutputPower = OutputPower = HeatOutputPower;                      //
      } else {                                                               // Heating Modes
        EstHeatingInputPower = EstInputPower;                                //
        HeatingOutputPower = OutputPower = HeatOutputPower;                  //
      }                                                                      //
    }                                                                        //
  }


  // Instant CoP measurement from computed estimates
  // Signed: useful heat delivered to the water (+) over estimated electrical input. A negative flow-return deltaT while
  // heating/DHW/defrosting means heat is being taken from the water, so the CoP is reported negative rather than being
  // folded into a large positive value. For genuine cooling the useful output is the heat removed, so it is flipped to read as a positive EER.
  // Only evaluated while the compressor is running, or while an immersion/booster is running on its own (CoP of about 1): with the
  // compressor off and no heater, the input estimate is just standby draw (~15 W scaled) and any residual flow/deltaT would otherwise
  // divide into a CoP of hundreds. The result is also bounded to a plausible range.
  const float CoP_Min_Input_kW = 0.05f;  // Below this the estimate is not trustworthy as a denominator
  const float CoP_Limit = 15.0f;         // Bound for transient spikes (e.g. compressor ramp-up, valve changeover, sensor lag)
  if ((CompressorFrequency > 0 || Non_HP_Mode) && EstInputPower >= CoP_Min_Input_kW) {
    bool CoolingMode = (HeatPump.Status.HeatCool == 1 && !DHW_Mode && HeatPump.Status.Defrost == 0 && !Non_HP_Mode);  // Genuine space cooling (not defrost, DHW or heater)
    float CoP_Output = CoolingMode ? -OutputPower : OutputPower;                                                      // Cooling: heat removed from the loop is the useful output
    Instant_CoP = CoP_Output / EstInputPower;
    if (Instant_CoP > CoP_Limit) {
      Instant_CoP = CoP_Limit;
    } else if (Instant_CoP < -CoP_Limit) {
      Instant_CoP = -CoP_Limit;
    }
  } else {
    Instant_CoP = 0;
  }

  if (!inDefrostWindow) {
    getOATRunningAverage(HeatPump.Status.OutsideTemperature);
  }
  if (OAT_isFull) {
    Outside_Air_Temp = OAT_average;
  } else {
    Outside_Air_Temp = HeatPump.Status.OutsideTemperature;
  }

  doc[F("HeaterFlow")] = HeatPump.Status.HeaterOutputFlowTemperature;
  doc[F("HeaterReturn")] = HeatPump.Status.HeaterReturnFlowTemperature;
  doc[F("FlowReturnDeltaT")] = HeatPump.Status.HeaterDeltaT;
  doc[F("OutsideTemp")] = round1(Outside_Air_Temp);
  doc[F("Defrost")] = DefrostModeString[HeatPump.Status.Defrost];
  doc[F("InputPower")] = HeatPump.Status.InputPower;    // Raw FTC value: kW without a meter, meter units with SW3-4 (for analysis)
  doc[F("HeaterPower")] = HeatPump.Status.OutputPower;  // Raw FTC value: kW heater power without a meter, meter units with SW3-8 (for analysis)
  doc[F("EstInputPower")] = round2(EstInputPower);
  doc[F("EstCoolingInputPower")] = round2(EstCoolingInputPower);
  doc[F("EstHeatingInputPower")] = round2(EstHeatingInputPower);
  doc[F("EstDHWInputPower")] = round2(EstDHWInputPower);
  doc[F("EstHeatOutputPower")] = round2(HeatOutputPower);
  doc[F("EstHeatingOutputPower")] = round2(HeatingOutputPower);
  doc[F("EstDHWOutputPower")] = round2(DHWOutputPower);
  doc[F("EstCoolOutputPower")] = round2(CoolOutputPower);
  doc[F("Instant_CoP")] = round2(Instant_CoP);
  doc[F("CompressorLimit")] = HeatPump.Status.CapacityLimit;  // % the FTC is sending to the outdoor unit, 100 = no limit
  doc[F("Compressor")] = CompressorFrequency;
  doc[F("CFrqs")].add(HeatPump.Status.Compressor1Freq);  // Cascade Array of Comp Frequency
  doc[F("CFrqs")].add(HeatPump.Status.Compressor2Freq);
  doc[F("CFrqs")].add(HeatPump.Status.Compressor3Freq);
  doc[F("CFrqs")].add(HeatPump.Status.Compressor4Freq);
  doc[F("SystemPower")] = SystemPowerModeString[HeatPump.Status.SystemPowerMode];
  doc[F("SystemOperationMode")] = SystemOperationModeText();
  doc[F("HolidayMode")] = HeatPump.Status.HolidayModeActive;
  doc[F("FlowRate")] = HeatPump.Status.PrimaryFlowRate;
  doc[F("PumpPWM")] = HeatPump.Status.PrimaryWaterPumpSpeed;
  doc[F("PumpPwr")] = HeatPump.Status.PumpPower;
  doc[F("RunHours")] = HeatPump.Status.RunHours;
  doc[F("HB_ID")] = Heart_Value;


  // Calculate Consumption/Delivered Energy Onboard
  // The meter is called on EVERY pass (idle included, mode -1) so its timestamps always advance and a sample only
  // ever covers the time since the previous pass, never the whole idle gap before the first sample of a run.
  int consumedMode = -1;
  double consumedKW = 0;
  if (EstHeatingInputPower != 0) {
    consumedMode = 0;
    consumedKW = EstHeatingInputPower;
  } else if (EstCoolingInputPower != 0) {
    consumedMode = 1;
    consumedKW = EstCoolingInputPower;
  } else if (EstDHWInputPower != 0) {
    consumedMode = 2;
    consumedKW = EstDHWInputPower;
  }

  int deliveredMode = -1;
  double deliveredKW = 0;
  if (HeatingOutputPower != 0) {
    deliveredMode = 3;
    deliveredKW = HeatingOutputPower;
  } else if (CoolOutputPower != 0) {
    deliveredMode = 4;
    deliveredKW = CoolOutputPower;
  } else if (DHWOutputPower != 0) {
    deliveredMode = 5;
    deliveredKW = DHWOutputPower;
  }

  updateEnergyMeter(round2(consumedKW), consumedMode, false);
  updateEnergyMeter(round2(deliveredKW), deliveredMode, true);


  serializeJson(doc, Buffer);
  MQTTClient1.publish(MQTT_STATUS_SYSTEM.c_str(), Buffer, false);
  MQTTClient2.publish(MQTT_2_STATUS_SYSTEM.c_str(), Buffer, false);
}

void AdvancedReport(void) {
  JsonDocument doc;
  char Buffer[2048];

  doc[F("FlowTMax")] = HeatPump.Status.FlowTempMax;
  doc[F("FlowTMin")] = HeatPump.Status.FlowTempMin;
  doc[F("BoilerFlow")] = HeatPump.Status.ExternalBoilerFlowTemperature;
  doc[F("BoilerReturn")] = HeatPump.Status.ExternalBoilerReturnTemperature;
  doc[F("MixingTemp")] = HeatPump.Status.MixingTemperature;
  doc[F("MixingStep")] = HeatPump.Status.MixingStep;
  doc[F("Immersion")] = OFF_ON_String[HeatPump.Status.ImmersionActive];
  doc[F("Booster")] = OFF_ON_String[HeatPump.Status.Booster1Active];
  doc[F("Booster2")] = OFF_ON_String[HeatPump.Status.Booster2Active];
  doc[F("Booster2Plus")] = OFF_ON_String[HeatPump.Status.Booster2PlusActive];
  doc[F("ThreeWayValve")] = HeatPump.Status.ThreeWayValve;
  doc[F("PrimaryWaterPump")] = OFF_ON_String[HeatPump.Status.PrimaryWaterPump];
  doc[F("RefrigeTemp")] = HeatPump.Status.RefrigeTemp;
  doc[F("CondensingTemp")] = HeatPump.Status.CondensingTemp;
  doc[F("HeatingActive")] = HeatingRunningBinary[HeatPump.Status.SystemOperationMode];
  doc[F("CoolingActive")] = CoolingRunningBinary[HeatPump.Status.SystemOperationMode];
  doc[F("BrineInletTemp")] = HeatPump.Status.TH32;
  doc[F("BrineOutletTemp")] = HeatPump.Status.TH34;
  doc[F("HB_ID")] = Heart_Value;

  serializeJson(doc, Buffer);
  MQTTClient1.publish(MQTT_STATUS_ADVANCED.c_str(), Buffer, false);
  MQTTClient2.publish(MQTT_2_STATUS_ADVANCED.c_str(), Buffer, false);
}



void EnergyReport(void) {
  JsonDocument doc;
  char Buffer[2048];
  time_t now;
  struct tm timeinfo;
  float heat_cop, cool_cop, dhw_cop, ctotal, dtotal, total_cop, ob_ctotal, ob_dtotal, ob_total_cop;

  // Energy Substitution and Data Checking
  bool DeliveredYesterday = false;
  bool ConsumedYesterday = false;
  // Check if we are in the 5-minute window right after midnight (12:00 AM - 12:05 AM)
  time(&now);
  localtime_r(&now, &timeinfo);


  bool inMidnightWindow = (timeinfo.tm_hour == 0 && timeinfo.tm_min < 5) || (timeinfo.tm_hour == 23 && timeinfo.tm_min > 58);

  if (!inMidnightWindow) {
    // Use exact 24h offset (86400 seconds) for yesterday's date check
    struct tm yesterday = timeinfo;
    yesterday.tm_mday -= 1;
    mktime(&yesterday);  // Auto-normalizes day/month/year boundaries

    if (yesterday.tm_mday == HeatPump.Status.DeliveredDateTimeStamp.tm_mday && yesterday.tm_mon == HeatPump.Status.DeliveredDateTimeStamp.tm_mon && yesterday.tm_year == HeatPump.Status.DeliveredDateTimeStamp.tm_year) {
      DeliveredYesterday = true;
    }

    if (yesterday.tm_mday == HeatPump.Status.ConsumedDateTimeStamp.tm_mday && yesterday.tm_mon == HeatPump.Status.ConsumedDateTimeStamp.tm_mon && yesterday.tm_year == HeatPump.Status.ConsumedDateTimeStamp.tm_year) {
      ConsumedYesterday = true;
    }

    // Only zero out data outside the 5-minute rollover period
    if (!DeliveredYesterday) { HeatPump.Status.DeliveredHeatingEnergy = HeatPump.Status.DeliveredCoolingEnergy = HeatPump.Status.DeliveredHotWaterEnergy = 0; }
    if (!ConsumedYesterday) { HeatPump.Status.ConsumedHeatingEnergy = HeatPump.Status.ConsumedCoolingEnergy = HeatPump.Status.ConsumedHotWaterEnergy = 0; }
  } else {   // Skip publishing during the volatile midnight rollover window
    return;  // Don't output misleading zeroed-out telemetry to MQTT
  }

  // Re-write the onboard data into the memory locations
  if (cumulativeEnergyYesterday[0] > 0 && HeatPump.Status.ConsumedHeatingEnergy == 0) { HeatPump.Status.ConsumedHeatingEnergy = cumulativeEnergyYesterday[0]; }
  if (cumulativeEnergyYesterday[1] > 0 && HeatPump.Status.ConsumedCoolingEnergy == 0) { HeatPump.Status.ConsumedCoolingEnergy = cumulativeEnergyYesterday[1]; }
  if (cumulativeEnergyYesterday[2] > 0 && HeatPump.Status.ConsumedHotWaterEnergy == 0) { HeatPump.Status.ConsumedHotWaterEnergy = cumulativeEnergyYesterday[2]; }
  if (cumulativeEnergyYesterday[3] > 0 && HeatPump.Status.DeliveredHeatingEnergy == 0) { HeatPump.Status.DeliveredHeatingEnergy = cumulativeEnergyYesterday[3]; }
  if (cumulativeEnergyYesterday[4] > 0 && HeatPump.Status.DeliveredCoolingEnergy == 0) { HeatPump.Status.DeliveredCoolingEnergy = cumulativeEnergyYesterday[4]; }
  if (cumulativeEnergyYesterday[5] > 0 && HeatPump.Status.DeliveredHotWaterEnergy == 0) { HeatPump.Status.DeliveredHotWaterEnergy = cumulativeEnergyYesterday[5]; }


  // A check for errors before calculating CoP
  if ((HeatPump.Status.DeliveredHeatingEnergy == 0) && (HeatPump.Status.ConsumedHeatingEnergy > 0)) {
    HeatPump.Status.ConsumedHeatingEnergy = 0;  // Re-write
  }
  if ((HeatPump.Status.DeliveredCoolingEnergy == 0) && (HeatPump.Status.ConsumedCoolingEnergy > 0)) {
    HeatPump.Status.ConsumedCoolingEnergy = 0;  // Re-write
  }
  if ((HeatPump.Status.DeliveredHotWaterEnergy == 0) && (HeatPump.Status.ConsumedHotWaterEnergy > 0)) {
    HeatPump.Status.ConsumedHotWaterEnergy = 0;  // Re-write
  }

  // CoP Calculations to avoid divide by 0 occuring
  if (HeatPump.Status.ConsumedHeatingEnergy > 0) {
    heat_cop = HeatPump.Status.DeliveredHeatingEnergy / HeatPump.Status.ConsumedHeatingEnergy;
  } else {
    heat_cop = 0;
  }
  if (HeatPump.Status.ConsumedCoolingEnergy > 0) {
    cool_cop = HeatPump.Status.DeliveredCoolingEnergy / HeatPump.Status.ConsumedCoolingEnergy;
  } else {
    cool_cop = 0;
  }
  if (HeatPump.Status.ConsumedHotWaterEnergy > 0) {
    dhw_cop = (HeatPump.Status.DeliveredHotWaterEnergy / HeatPump.Status.ConsumedHotWaterEnergy);
  } else {
    dhw_cop = 0;
  }

  // CoP Totals
  ctotal = (HeatPump.Status.ConsumedHeatingEnergy + HeatPump.Status.ConsumedCoolingEnergy + HeatPump.Status.ConsumedHotWaterEnergy);
  dtotal = (HeatPump.Status.DeliveredHeatingEnergy + HeatPump.Status.DeliveredCoolingEnergy + HeatPump.Status.DeliveredHotWaterEnergy);
  ob_ctotal = cumulativeEnergyToday[0] + cumulativeEnergyToday[1] + cumulativeEnergyToday[2];
  ob_dtotal = cumulativeEnergyToday[3] + cumulativeEnergyToday[4] + cumulativeEnergyToday[5];

  if (ctotal != 0) {
    total_cop = dtotal / ctotal;
  } else {
    total_cop = 0;
  }

  if (ob_ctotal != 0) {
    ob_total_cop = ob_dtotal / ob_ctotal;
  } else {
    ob_total_cop = 0;
  }




  // Write into the JSON with 2dp rounding
  doc[F("CHEAT")] = round2(HeatPump.Status.ConsumedHeatingEnergy);
  doc[F("CCOOL")] = round2(HeatPump.Status.ConsumedCoolingEnergy);
  doc[F("CDHW")] = round2(HeatPump.Status.ConsumedHotWaterEnergy);
  doc[F("DHEAT")] = round2(HeatPump.Status.DeliveredHeatingEnergy);
  doc[F("DCOOL")] = round2(HeatPump.Status.DeliveredCoolingEnergy);
  doc[F("DDHW")] = round2(HeatPump.Status.DeliveredHotWaterEnergy);
  doc[F("CTOTAL")] = round2(ctotal);
  doc[F("DTOTAL")] = round2(dtotal);
  doc[F("HEAT_CoP")] = round2(heat_cop);
  doc[F("COOL_CoP")] = round2(cool_cop);
  doc[F("DHW_CoP")] = round2(dhw_cop);
  doc[F("TOTAL_CoP")] = round2(total_cop);
  doc[F("ConsumedTotalInc")] = HeatPump.Status.EnergyConsumedIncreasing;

  doc[F("OB_CHEAT_YDay")] = round2(cumulativeEnergyYesterday[0]);
  doc[F("OB_CCOOL_YDay")] = round2(cumulativeEnergyYesterday[1]);
  doc[F("OB_CDHW_YDay")] = round2(cumulativeEnergyYesterday[2]);
  doc[F("OB_DHEAT_YDay")] = round2(cumulativeEnergyYesterday[3]);
  doc[F("OB_DCOOL_YDay")] = round2(cumulativeEnergyYesterday[4]);
  doc[F("OB_DDHW_YDay")] = round2(cumulativeEnergyYesterday[5]);
  doc[F("OB_CHEAT_TDay")] = round2(cumulativeEnergyToday[0]);
  doc[F("OB_CCOOL_TDay")] = round2(cumulativeEnergyToday[1]);
  doc[F("OB_CDHW_TDay")] = round2(cumulativeEnergyToday[2]);
  doc[F("OB_DHEAT_TDay")] = round2(cumulativeEnergyToday[3]);
  doc[F("OB_DCOOL_TDay")] = round2(cumulativeEnergyToday[4]);
  doc[F("OB_DDHW_TDay")] = round2(cumulativeEnergyToday[5]);
  doc[F("OB_CTOTAL_TDay")] = round2(ob_ctotal);
  doc[F("OB_DTOTAL_TDay")] = round2(ob_dtotal);
  doc[F("OB_TOTAL_CoP_TDay")] = round2(ob_total_cop);


  doc[F("HB_ID")] = Heart_Value;
  serializeJson(doc, Buffer);
  MQTTClient1.publish(MQTT_STATUS_ENERGY.c_str(), Buffer, false);
  MQTTClient2.publish(MQTT_2_STATUS_ENERGY.c_str(), Buffer, false);
}


void AdvancedTwoReport(void) {
  JsonDocument doc;
  char Buffer[1536];  // 1.5KB: room for the learned floor table (service code 990)

  int ErrorCode = ((String(HeatPump.Status.ErrCode1, HEX)).toInt() * 100) + (String(HeatPump.Status.ErrCode2, HEX)).toInt();

  if (ErrorCode == 8000 || ErrorCode == 0) {
    doc[F("ErrCode")] = String("Normal");
  } else {
    doc[F("ErrCode")] = ErrorCode;
  }

  doc[F("SvrControlMode")] = HeatPump.Status.SvrControlMode;
  doc[F("WaterPump2")] = OFF_ON_String[HeatPump.Status.WaterPump2];
  doc[F("WaterPump4")] = OFF_ON_String[HeatPump.Status.WaterPump4];
  if (!HeatPump.Status.Simple2Zone) {
    doc[F("WaterPump3")] = OFF_ON_String[HeatPump.Status.WaterPump3a];
  } else {
    doc[F("WaterPump3")] = OFF_ON_String[HeatPump.Status.WaterPump3b];
  }
  doc[F("WaterPump13")] = OFF_ON_String[HeatPump.Status.WaterPump13];
  doc[F("ThreeWayValve2")] = HeatPump.Status.ThreeWayValve2;
  doc[F("RefrigeFltCode")] = RefrigeFltCodeString[HeatPump.Status.RefrigeFltCode];


  String FltCodeString = String(FltCodeLetterOne[HeatPump.Status.FltCode1]) + String(FltCodeLetterTwo[HeatPump.Status.FltCode2]);
  if (FltCodeString == "A0") {
    doc[F("FltCode")] = String("Normal");
  } else {
    doc[F("FltCode")] = String(FltCodeString);
  }

  doc[F("Z1TstatDemand")] = OFF_ON_String[HeatPump.Status.Zone1ThermostatDemand];
  doc[F("Z2TstatDemand")] = OFF_ON_String[HeatPump.Status.Zone2ThermostatDemand];
  doc[F("OTstatDemand")] = OFF_ON_String[HeatPump.Status.OutdoorThermostatDemand];
  doc[F("OpMode")] = HPControlModeString[HeatPump.Status.HeatCool];

  if (SvcRequested == HeatPump.Status.LastServiceCodeNumber) {
    SvcReply = HeatPump.Status.ServiceCodeReply;
  }

  doc[F("LastSvc")] = SvcRequested;
  if (SvcRequested == 990) {  // Learned floor table: [[outdoor bucket C, floor Hz], ...] for learned buckets only
    JsonArray table = doc[F("LastSvcReply")].to<JsonArray>();
    for (int i = 0; i < FLOOR_BUCKETS; i++) {
      if (FloorHz[i] == 0) { continue; }
      JsonArray row = table.add<JsonArray>();
      row.add(i - 20);      // Bucket covers (i - 20)C to (i - 19)C
      row.add(FloorHz[i]);  // Lowest heating frequency held 5 min
    }
  } else {
    doc[F("LastSvcReply")] = SvcReply;
  }
  doc[F("HB_ID")] = Heart_Value;

  if (measureJson(doc) >= sizeof(Buffer)) { doc[F("LastSvcReply")] = -1; }  // Never publish truncated JSON (-1 = table too large for the buffer)
  serializeJson(doc, Buffer);
  MQTTClient1.publish(MQTT_STATUS_ADVANCED_TWO.c_str(), Buffer, false);
  MQTTClient2.publish(MQTT_2_STATUS_ADVANCED_TWO.c_str(), Buffer, false);
}

void StatusReport(void) {
  JsonDocument doc;
  char Buffer[2048];
  char TmBuffer[32];
  bool changemade = false;
  String DeviceType = "None";

  doc[F("SSID")] = WiFi.SSID();
  doc[F("RSSI")] = WiFi.RSSI();
#if defined(ESP32) && !defined(ARDUINO_WT32_ETH01)
  doc[F("RoamCount")] = RoamCount;
#endif
  doc[F("Uptime")] = (millis() / 1000 / 60);  // Subject to rollover
#ifdef ARDUINO_WT32_ETH01
  doc[F("IP")] = ETH.localIP().toString();
#else
  doc[F("IP")] = WiFi.localIP().toString();
#endif
  doc[F("Firmware")] = FirmwareVersion + Language;
#ifdef ESP32  // Define the M5Stack LED
  doc[F("CPUTemp")] = round2(temperatureRead());
#endif
#ifdef ESP8266  // Define the M5Stack LED
  doc[F("CPUTemp")] = "None";
#endif
  doc[F("CPULoopTime")] = CPULoopSpeed;
  doc[F("CPULoopTimeMax")] = CPULoopSpeedMax;  // Longest pass since the last StatusReport: shows blocking calls (MQTT connect attempts, delays) that one sample misses
  CPULoopSpeedMax = 0;
  doc[F("FTCLoopTime")] = FTCLoopSpeed;
  doc[F("FTCReplyTime")] = HeatPump.Lastmsbetweenmsg();
  doc[F("FTCVersion")] = FTCString[HeatPump.Status.FTCVersion];
  doc[F("FTCSoftwareVersion")] = HeatPump.Status.FTCSoftware;
  if (HeatPump.Status.OutdoorFirmware[0] != 0) {  // Service code 90, null until answered (as the service code values in ConfigurationReport)
    doc[F("OutdoorSoftwareVersion")] = HeatPump.Status.OutdoorFirmware;
  } else {
    doc[F("OutdoorSoftwareVersion")] = nullptr;
  }
  if (!MELCloud_Adapter_Connected) {
    doc[F("MELCloud_Status")] = "Adapter Disconnected";
  } else if (!MELCloud.Status.SessionActive) {
    doc[F("MELCloud_Status")] = "Connecting";  // Heard from, but the handshake is not complete
  } else {
    doc[F("MELCloud_Status")] = MELCloudStatusString[MELCloud.Status.MEL_Online];
  }
  doc[F("MELCloud_Write_Blocking")] = unitSettings.BlockWriteFromMELCloud;
  strftime(TmBuffer, sizeof(TmBuffer), "%FT%T", &HeatPump.Status.DateTimeStamp);
  doc[F("FTCTime")] = TmBuffer;

  // Device Type Connected
  if (HeatPump.PrevConnected) {
    DeviceType = "A2W";
  } else if (AC.PrevConnected) {
    DeviceType = "A2A";
  }
  doc[F("DeviceType")] = DeviceType;
  if (HeatPump.PrevConnected) { doc[F("SCMFailsafe")] = SCMFailsafeTripped ? "Tripped" : "Normal"; }  // Tripped: Server Control Mode was left because no MQTT broker was connected for 5 min


  // Verify Outdoor Unit Size set by selector against outdoor unit Service Code Read and adjust if required
  if (HeatPump.Status.OutdoorUnitCapacity > 0) {
    if (HeatPump.Status.OutdoorUnitCapacity == 9 && (unitSettings.UnitSize < 4.0 || unitSettings.UnitSize > 5.0)) {  // 3.5kW
      unitSettings.UnitSize = 4.0;
      changemade = true;
    } else if (HeatPump.Status.OutdoorUnitCapacity == 10 && (unitSettings.UnitSize < 4.0 || unitSettings.UnitSize > 5.0)) {  // 5kW
      unitSettings.UnitSize = 5.0;
      changemade = true;
    } else if (HeatPump.Status.OutdoorUnitCapacity == 11 && unitSettings.UnitSize != 6.0) {  // 6kW
      unitSettings.UnitSize = 6.0;
      changemade = true;
    } else if (HeatPump.Status.OutdoorUnitCapacity == 14 && (unitSettings.UnitSize < 7.5 || unitSettings.UnitSize > 8.5)) {  // 8.5kW
      unitSettings.UnitSize = 8.5;
      changemade = true;
    } else if (HeatPump.Status.OutdoorUnitCapacity == 20 && (unitSettings.UnitSize < 10 || unitSettings.UnitSize > 11.2)) {  // 10kW
      unitSettings.UnitSize = 10.0;
      changemade = true;
    } else if (HeatPump.Status.OutdoorUnitCapacity == 25 && (unitSettings.UnitSize < 12 || unitSettings.UnitSize > 14)) {  // 12.5kW or 14kW (14kW monobloc shows as 25, 14kW split shows 14)
      unitSettings.UnitSize = 12.0;
      changemade = true;
    } else if (HeatPump.Status.OutdoorUnitCapacity == 28 && (unitSettings.UnitSize < 12 || unitSettings.UnitSize > 14)) {  // 14kW mono
      unitSettings.UnitSize = 14.0;
      changemade = true;
    } else if (HeatPump.Status.OutdoorUnitCapacity >= 40 && unitSettings.UnitSize != 23.0) {  // 17, 20 or 25kW  ( 23kW Split )
      unitSettings.UnitSize = 23.0;
      changemade = true;
    }
    if (changemade) { shouldSaveConfig = true; }
  }
  doc[F("UnitSize")] = String(unitSettings.UnitSize, 1);



  if (round2(unitSettings.GlycolStrength) == 4.18) {
    doc[F("Glycol")] = "0%";
  } else if (round2(unitSettings.GlycolStrength) == 4.12) {
    doc[F("Glycol")] = "10%";
  } else if (round2(unitSettings.GlycolStrength) == 4.10) {
    doc[F("Glycol")] = "15%";
  } else if (round2(unitSettings.GlycolStrength) == 4.07) {
    doc[F("Glycol")] = "20%";
  } else if (round2(unitSettings.GlycolStrength) == 3.98) {
    doc[F("Glycol")] = "25%";
  } else if (round2(unitSettings.GlycolStrength) == 3.9) {
    doc[F("Glycol")] = "30%";
  }
  doc[F("WebPassword")] = unitSettings.WebAuthEnabled ? "********" : "disabled";  // Placeholder for the Home Assistant entity - the stored password is never published
  doc[F("HB_ID")] = Heart_Value;

  serializeJson(doc, Buffer);
  MQTTClient1.publish(MQTT_STATUS_WIFISTATUS.c_str(), Buffer, false);
  MQTTClient2.publish(MQTT_2_STATUS_WIFISTATUS.c_str(), Buffer, false);
  MQTTClient1.publish(MQTT_LWT.c_str(), "online", true);
  MQTTClient2.publish(MQTT_2_LWT.c_str(), "online", true);
}

void UpdateReport(void) {
  JsonDocument doc;
  char Buffer[512];

  doc[F("installed_version")] = FirmwareVersion;
  doc[F("latest_version")] = LatestFirmwareVersion;
  if (update_in_progress) {
    doc[F("in_progress")] = true;
  } else {
    doc[F("in_progress")] = false;
  }
  doc[F("release_summary")] = update_summary;

  serializeJson(doc, Buffer);
  MQTTClient1.publish(MQTT_STATUS_WIFISTATUS_UPDATE.c_str(), Buffer, false);
  MQTTClient2.publish(MQTT_2_STATUS_WIFISTATUS_UPDATE.c_str(), Buffer, false);
}

// Adds a value read by service code to a report, or null if this unit has not answered that code
void AddServiceValue(JsonDocument& doc, const __FlashStringHelper* Key, uint8_t ServiceCode, int16_t Value) {
  if (HeatPump.Status.ServiceCodesAnswered & (1UL << ServiceCode)) {
    doc[Key] = Value;
  } else {
    doc[Key] = nullptr;
  }
}

void ConfigurationReport(void) {
  JsonDocument doc;
  char Buffer[2048];

  doc[F("DipSw1")] = decimalToBinary(HeatPump.Status.DipSwitch1);
  doc[F("DipSw2")] = decimalToBinary(HeatPump.Status.DipSwitch2);
  doc[F("DipSw3")] = decimalToBinary(HeatPump.Status.DipSwitch3);
  doc[F("DipSw4")] = decimalToBinary(HeatPump.Status.DipSwitch4);
  doc[F("DipSw5")] = decimalToBinary(HeatPump.Status.DipSwitch5);
  doc[F("DipSw6")] = decimalToBinary(HeatPump.Status.DipSwitch6);
  doc[F("DipSw7")] = decimalToBinary(HeatPump.Status.DipSwitch7);
  doc[F("HasCooling")] = HeatPump.Status.HasCooling;
  doc[F("Has2Zone")] = HeatPump.Status.Has2Zone;
  doc[F("HasSimple2Zone")] = HeatPump.Status.Simple2Zone;
  doc[F("RefrigerantType")] = HeatPump.Status.RefrigerantType;
  doc[F("ExtUnitSensors")] = HeatPump.Status.OutdoorExtendedSensors;
  doc[F("HasR290DualComp")] = HeatPump.Status.HasR290DualComp;
  doc[F("HasElectricMeter")] = HeatPump.Status.HasElectricMeter;
  doc[F("HasHeatMeter")] = HeatPump.Status.HasHeatMeter;
  // Service code values: null until the unit has answered that code, which Home Assistant shows as Unknown. Some units (FTC4, small SUZ) never answer.
  // Leaving the key out logs a template warning or error on every report, and SVCPopulated only means every code has been asked for, so it let a false 0 through (#97)
  AddServiceValue(doc, F("CompOpTimes"), 3, HeatPump.Status.CompOpTimes);
  AddServiceValue(doc, F("LiquidTemp"), 5, HeatPump.Status.LiquidTemp);
  AddServiceValue(doc, F("TH4Discharge"), 4, HeatPump.Status.TH4Discharge);
  AddServiceValue(doc, F("Superheat"), 12, HeatPump.Status.Superheat);
  AddServiceValue(doc, F("Subcool"), 13, HeatPump.Status.Subcool);
  AddServiceValue(doc, F("TH8HeatSink"), 10, HeatPump.Status.TH8HeatSink);
  AddServiceValue(doc, F("TH6Pipe"), 7, HeatPump.Status.TH6Pipe);
  AddServiceValue(doc, F("TH32Pipe"), 6, HeatPump.Status.TH32Pipe);
  AddServiceValue(doc, F("Fan1RPM"), 19, HeatPump.Status.Fan1RPM);
  AddServiceValue(doc, F("Fan2RPM"), 20, HeatPump.Status.Fan2RPM);
  AddServiceValue(doc, F("LEVA"), 22, HeatPump.Status.LEVA);
  AddServiceValue(doc, F("LEVB"), 23, HeatPump.Status.LEVB);
  AddServiceValue(doc, F("LEVC"), 24, HeatPump.Status.LEVC);  // Only Applies to multi-compressor units e.g. R290
  //AddServiceValue(doc, F("R290FixedRun"), 54, HeatPump.Status.Contactor52C);  // Only Applies to multi-compressor units e.g. R290. Code 54 is outside ServiceCodesAnswered (0-31)
  AddServiceValue(doc, F("TH33"), 8, HeatPump.Status.TH33);

  doc[F("HB_ID")] = Heart_Value;

  serializeJson(doc, Buffer);
  MQTTClient1.publish(MQTT_STATUS_CONFIGURATION.c_str(), Buffer, false);
  MQTTClient2.publish(MQTT_2_STATUS_CONFIGURATION.c_str(), Buffer, false);
}

void CompCurveReport(void) {
  JsonDocument storeddoc;
  deserializeJson(storeddoc, unitSettings.CompCurve);  // Extract Saved to Flash Settings
  char Buffer[2048];

  // Add to saved settings with live
  storeddoc[F("zone1")]["active"] = unitSettings.z1_active;
  storeddoc[F("zone1")]["room_influence_active"] = unitSettings.z1_room_influence_active;
  storeddoc[F("zone1")]["use_local_tsensor"] = unitSettings.z1_use_local_sensor;
  storeddoc[F("zone1")]["room_setpoint"] = unitSettings.z1_room_setpoint;
  storeddoc[F("zone1")]["room_temperature"] = unitSettings.z1_room_temperature;
  storeddoc[F("zone1")]["manual_offset"] = unitSettings.z1_manual_offset;
  storeddoc[F("zone1")]["temp_offset"] = unitSettings.z1_temp_offset;
  storeddoc[F("zone1")]["wind_offset"] = unitSettings.z1_wind_offset;
  storeddoc[F("zone1")]["calculated_FSP"] = Z1_CurveFSP;
  storeddoc[F("zone2")]["active"] = unitSettings.z2_active;
  storeddoc[F("zone2")]["room_influence_active"] = unitSettings.z2_room_influence_active;
  storeddoc[F("zone2")]["use_local_tsensor"] = unitSettings.z2_use_local_sensor;
  storeddoc[F("zone2")]["room_setpoint"] = unitSettings.z2_room_setpoint;
  storeddoc[F("zone2")]["room_temperature"] = unitSettings.z2_room_temperature;
  storeddoc[F("zone2")]["manual_offset"] = unitSettings.z2_manual_offset;
  storeddoc[F("zone2")]["temp_offset"] = unitSettings.z2_temp_offset;
  storeddoc[F("zone2")]["wind_offset"] = unitSettings.z2_wind_offset;
  storeddoc[F("zone2")]["calculated_FSP"] = Z2_CurveFSP;
  storeddoc[F("use_local_outdoor")] = unitSettings.use_local_outdoor;
  storeddoc[F("cloud_outdoor")] = unitSettings.cloud_outdoor;
  storeddoc[F("max_flow_overshoot")] = unitSettings.max_flow_overshoot;
  storeddoc[F("floor_allowance")] = unitSettings.floor_allowance;
  storeddoc[F("room_stop_hyst")] = unitSettings.room_stop_hyst;

  storeddoc[F("HB_ID")] = Heart_Value;

  serializeJson(storeddoc, Buffer);
  MQTTClient1.publish(MQTT_STATUS_CURVE.c_str(), Buffer, false);
  MQTTClient2.publish(MQTT_2_STATUS_CURVE.c_str(), Buffer, false);
}

void ActiveControlReport(void) {
  JsonDocument doc;
  char Buffer[1024];
  String CycleProtectionStatus = "";

  doc[F("ShortCycleProtectionEnabled")] = unitSettings.shortcycleprotectionenabled ? 1 : 0;

  if (FlowFollowingActive || Flow_Inc_Count > 0) { CycleProtectionStatus = "Anti-Stop Flow Temperature Following Active (+" + String(FollowOffset, 1) + "C" + (AtFloorNow && unitSettings.floor_allowance > unitSettings.max_flow_overshoot ? ", at floor" : "") + ")"; }
  if (CurveLetdownActive) { CycleProtectionStatus = "Curve Flow Temperature Letdown Active (+" + String(FollowOffset, 1) + "C)"; }
  if (DHWFlowFollowingActive) { CycleProtectionStatus = "DHW Flow Temperature Following Active"; }
  if (PostDHWTimer) { CycleProtectionStatus = "Post DHW Flow Temperature Letdown Active"; }  // After the DHW line, so it takes over once Hot Water has ended
  if (ShortCycleProtectionActive) { CycleProtectionStatus = "Short Cycle Lockout Active"; }
  if ((!FlowFollowingActive && Flow_Inc_Count == 0) && !DHWFlowFollowingActive && !PostDHWTimer && !ShortCycleProtectionActive) { CycleProtectionStatus = unitSettings.shortcycleprotectionenabled ? "Inactive" : "Disabled"; }

  doc[F("ShortCycleProtectionActive")] = CycleProtectionStatus;
  doc[F("ShortCycleReason")] = ShortCycleReason[ShortCycleCauseNumber];

  if (unitSettings.fixedlockoutduration == 0) {
    doc[F("FixedShortCycleLockoutDuration")] = String("Disabled (Automatic)");
  } else {
    doc[F("FixedShortCycleLockoutDuration")] = unitSettings.fixedlockoutduration;
  }
  doc[F("ShortCycleLockoutDuration")] = lockoutdurationMillis;
  doc[F("LastCompressorPeriods")][0] = CompressorPeriodDurations[0];
  doc[F("LastCompressorPeriods")][1] = CompressorPeriodDurations[1];
  doc[F("FlowTemp_Target")] = FlowTemp_Target;
  doc[F("FlowIncrementCounter")] = Flow_Inc_Count;
  doc[F("FollowOffset")] = roundToOneDecimal(FollowOffset);
  doc[F("LetdownGap")] = roundToOneDecimal(LetdownGapNow);  // 0.7, or 0.5 if this unit has stopped twice straight after a letdown write
  doc[F("LearnedFloorHz")] = FloorHzNow;  // 0 = not yet learned for the current outdoor temperature
  doc[F("AtFloor")] = AtFloorNow ? 1 : 0;
  doc[F("FloorAllowance")] = unitSettings.floor_allowance;
  doc[F("FloorRunEnded")] = FloorRunEnded ? 1 : 0;
  doc[F("HB_ID")] = Heart_Value;

  serializeJson(doc, Buffer);
  MQTTClient1.publish(MQTT_STATUS_ACTV_CTRL.c_str(), Buffer, false);
  MQTTClient2.publish(MQTT_2_STATUS_ACTV_CTRL.c_str(), Buffer, false);
}


void ACReport(void) {
  JsonDocument doc;
  char Buffer[2048];



  int ErrorCode = ((String(AC.Status.ErrCode1, HEX)).toInt() * 100) + (String(AC.Status.ErrCode2, HEX)).toInt();

  if (ErrorCode == 8000 || ErrorCode == 0) {
    doc[F("ErrCode")] = String("Normal");
  } else {
    doc[F("ErrCode")] = ErrorCode;
  }


  if (AC.Status.FltCode1 == 0 && AC.Status.FltCode2 == 0) {  // "A0"
    doc[F("FltCode")] = String("Normal");
  } else if (AC.Status.FltCode1 < 8 && AC.Status.FltCode2 < 22) {  // Within FltCodeLetterOne / FltCodeLetterTwo
    doc[F("FltCode")] = String(FltCodeLetterOne[AC.Status.FltCode1]) + String(FltCodeLetterTwo[AC.Status.FltCode2]);
  } else {  // Not a known letter pair, show the raw values
    doc[F("FltCode")] = String("0x") + String(AC.Status.FltCode1, HEX) + String(" 0x") + String(AC.Status.FltCode2, HEX);
  }

  doc[F("InPwr")] = AC.Status.InputPower;
  doc[F("LPwr")] = AC.Status.LifePower;

  //doc[F("InPwr1")] = AC.Status.InputPower1;
  //doc[F("InPwr2")] = AC.Status.InputPower2;
  doc[F("LPwr1")] = AC.Status.LifePower1;
  doc[F("LPwr2")] = AC.Status.LifePower2;

  doc[F("Status")] = AC.Status.Status;
  doc[F("FAct")] = AC.Status.FanActual;
  doc[F("Auto")] = AC.Status.AutoMode;


  if (AC.Status.RmtempMode) {
    doc[F("RoomTemp")] = AC.lookupByteMapValue(AC.ROOM_TEMP_MAP, AC.ROOM_TEMP, 32, AC.Status.RoomTemp);
  } else {
    doc[F("RoomTemp")] = AC.Status.RoomTempFloat;
  }

  if (!AC.Status.tempMode) {
    doc[F("SetpointTemp")] = AC.lookupByteMapValue(AC.TEMP_MAP, AC.TEMP, 16, AC.Status.Temperature);
  } else {
    doc[F("SetpointTemp")] = AC.Status.Temperature;
  }

  doc[F("RemoteTempOn")] = unitSettings.RemoteTempOn;
  doc[F("RemoteTemp")] = unitSettings.ac_remote_room_temp;

  doc[F("RPhbt")] = AC.Status.remoteProhibit;
  doc[F("OAT")] = AC.Status.OAT;
  doc[F("Rtme")] = AC.Status.Runtime;

  doc[F("fltr")] = (AC.Status.Status == 0x01);
  doc[F("dfrst")] = (AC.Status.Status == 0x02);
  doc[F("prht")] = (AC.Status.Status == 0x04);
  doc[F("sby")] = (AC.Status.Status == 0x08);


  doc[F("Fan")] = AC.lookupByteMapValue(AC.FAN_HA_MAP, AC.FAN, 6, AC.Status.fan);
  doc[F("Vane")] = AC.lookupByteMapValue(AC.VANE_MAP, AC.VANE, 7, AC.Status.vane);
  doc[F("wideVane")] = AC.lookupByteMapValue(AC.WIDEVANE_MAP, AC.WIDEVANE, 7, AC.Status.wideVane & 0x0F);
  doc[F("iSee")] = AC.Status.isee;
  if (AC.Status.SystemPowerMode == 0x00) {  // Powered off - present as the HA climate "off" mode
    doc[F("mode")] = "off";
    doc[F("action")] = "off";
  } else {
    doc[F("mode")] = AC.lookupByteMapValue(AC.MODE_MAP, AC.MODE, 5, AC.Status.isee ? (AC.Status.Buffer04 - 0x08) : AC.Status.Buffer04);
    if (!AC.Status.Operating) {
      doc[F("action")] = "idle";
    } else {
      doc[F("action")] = AC.lookupByteMapValue(AC.MODE_HA_MAP, AC.MODE, 5, AC.Status.isee ? (AC.Status.Buffer04 - 0x08) : AC.Status.Buffer04);
    }
  }
  doc[F("compressorFreq")] = AC.Status.CompressorFrequency;

  doc[F("power")] = AC.lookupByteMapValue(AC.POWER_MAP, AC.POWER, 2, AC.Status.SystemPowerMode);
  doc[F("timermode")] = AC.lookupByteMapValue(AC.TIMER_MODE_MAP, AC.TIMER_MODE, 4, AC.Status.Timermode);
  doc[F("onMinsSet")] = AC.Status.onMinutesSet;
  doc[F("onMinsRemain")] = AC.Status.onMinutesRemaining;
  doc[F("offMinsSet")] = AC.Status.offMinutesSet;
  doc[F("offMinsRemain")] = AC.Status.offMinutesRemaining;
  doc[F("HasHozVane")] = AC.Status.SupportsHozVane;
  doc[F("HB_ID")] = Heart_Value;

  serializeJson(doc, Buffer);
  MQTTClient1.publish(MQTT_STATUS_AC.c_str(), Buffer, false);
  MQTTClient2.publish(MQTT_2_STATUS_AC.c_str(), Buffer, false);
}

void PublishAllReports(void) {
  // Increment the Heatbeat ID Counter
  ++Heart_Value;
  if (Heart_Value > Heartbeat_Range) {
    Heart_Value = 1;
  }

  Zone1Report();
  Zone2Report();
  HotWaterReport();
  SystemReport();
  ConfigurationReport();
  AdvancedReport();
  AdvancedTwoReport();
  EnergyReport();
  StatusReport();
  CompCurveReport();
  ActiveControlReport();
  UpdateReport();

  FlashGreenLED();
  DEBUG_PRINTLN(F("MQTT Published!"));
}


void PublishAllACReports(void) {
  // Increment the Heatbeat ID Counter
  ++Heart_Value;
  if (Heart_Value > Heartbeat_Range) {
    Heart_Value = 1;
  }

  ACReport();
  StatusReport();
  FlashGreenLED();
  DEBUG_PRINTLN(F("MQTT Published!"));
}

void FastPublish(void) {
  if (HeatPump.Status.FTCVersion != 0) {
    SystemReport();
    HotWaterReport();
    AdvancedReport();
    AdvancedTwoReport();
  }  // Don't fast publish until at least whole data set gathering is complete
  else {
    UpdateReport();
  }
}


void FlashGreenLED(void) {
#ifdef ARDUINO_M5STACK_ATOMS3  // Define the M5Stack LED
  myLED.setPixel(0, L_GREEN, 1);
  myLED.brightness(255, 1);
#endif
#ifdef ESP8266                        // Define the Witty ESP8266 Ports
  digitalWrite(Green_RGB_LED, HIGH);  // Flash the Green LED full brightness
#endif
  delay(10);                       // Hold for 10ms then WiFi brightness will return it to 25%
#ifdef ESP8266                     // Define the Witty ESP8266 Ports
  analogWrite(Green_RGB_LED, 30);  // Green LED on, 25% brightness
#endif
#ifdef ARDUINO_M5STACK_ATOMS3  // Define the M5Stack LED
  myLED.brightness(LED_BRIGHT, 1);
#endif
}

void setupTelnet() {
  TelnetServer.onConnect(onTelnetConnect);
  TelnetServer.onConnectionAttempt(onTelnetConnectionAttempt);
  TelnetServer.onReconnect(onTelnetReconnect);
  TelnetServer.onDisconnect(onTelnetDisconnect);
}

void startTelnet() {
  DEBUG_PRINT(F("Telnet: "));
#ifdef ARDUINO_WT32_ETH01
  if (TelnetServer.begin(23, false)) {
#else
  if (TelnetServer.begin()) {
#endif
    DEBUG_PRINTLN(F("Telnet Running"));
  } else {
    DEBUG_PRINTLN(F("Telnet Error"));
  }
}

void stopTelnet() {
  //DEBUG_PRINTLN(F("Stopping Telnet"));
  TelnetServer.stop();
}

void onTelnetConnect(String ip) {
  //DEBUG_PRINT(F("Telnet: "));
  //DEBUG_PRINT(ip);
  //DEBUG_PRINTLN(F(" connected"));
  TelnetServer.println("\nWelcome " + TelnetServer.getIP());
  TelnetServer.println(F("(Use ^] + q  to disconnect.)"));
}

void onTelnetDisconnect(String ip) {
  //DEBUG_PRINT(F("Telnet: "));
  //DEBUG_PRINT(ip);
  //DEBUG_PRINTLN(F(" disconnected"));
}

void onTelnetReconnect(String ip) {
  //DEBUG_PRINT(F("Telnet: "));
  //DEBUG_PRINT(ip);
  //DEBUG_PRINTLN(F(" reconnected"));
}

void onTelnetConnectionAttempt(String ip) {
  //DEBUG_PRINT(F("Telnet: "));
  //DEBUG_PRINT(ip);
  //DEBUG_PRINTLN(F(" tried to connected"));
}

float roundToOneDecimal(float value) {
  return ((round(value * 10.0)) / 10.0);
}

double round0(double value) {
  return (int)(value);
}
double round1(double value) {
  return lround(value * 10) / 10.0;  // (int)(x + 0.5) rounds negative values the wrong way, -3.0 was published as -2.9
}
double round2(double value) {
  return lround(value * 100) / 100.0;
}

String decimalToBinary(int decimal) {
  String binary = "";

  for (int i = 0; i < 8; i++) {  // 8 bits for a byte
    binary += (decimal >> i) & 1 ? '1' : '0';
  }

  return binary;
}

void write_thermostats() {
  if (HeatPump.Status.Zone1TemperatureSetpoint > 0 && HeatPump.Status.Zone1Temperature > 0) { HeatPump.SetZoneTempSetpoint(HeatPump.Status.Zone1TemperatureSetpoint, HeatPump.Status.HeatingControlModeZ1, ZONE1); }
  if (HeatPump.Status.Has2Zone && HeatPump.Status.Zone2TemperatureSetpoint > 0 && HeatPump.Status.Zone2Temperature > 0) { HeatPump.SetZoneTempSetpoint(HeatPump.Status.Zone2TemperatureSetpoint, HeatPump.Status.HeatingControlModeZ2, ZONE2); }
}

// In Hot Water mode keep the Zone 1 FSP following the actual flow, so the hand back to heating starts inside the FTC stop band (flow > FSP + 2.0C).
// Runs on its own 30s timer, in the same pass as TriggerStateMachines(). It used to write on every tick, changed or not: the writes + 10s read pause left
// too little of each 30s window for the 22s read cycle, so no read cycle completed for the whole DHW run (no UpdateComplete, messages late in the cycle
// such as 0x01 / 0x02 / 0xA1 / 0xA2 never re-read), and each write OK ran a blocking MQTT connect when broker 1 was down.
// Now it writes only when the flow has moved DHW_Follow_Min_Change from the value it last wrote, and never on top of a queued write.
// Compared with its own last write, not the FTC's reported FSP, so a value the FTC stores differently cannot cause a rewrite on every tick.
void dhw_flow_follower() {
  static float DHWFollowFSP = 0;  // FSP last written by DHW following in this run
  // DHWActive (0x05) is read after the operation mode (0x26), so it can still be set once Hot Water has ended: check the mode too, or this could overwrite the hand back (#95)
  const bool DHWMode = (HeatPump.Status.SystemOperationMode == 1 || HeatPump.Status.SystemOperationMode == 6);
  // Zone 1 Comp Curve only: this writes the Zone 1 FSP, and only the Zone 1 curve hands it back afterwards
  if (DHWMode && HeatPump.Status.DHWActive == 1 && HeatPump.Status.HeatingControlModeZ1 == 1 && unitSettings.shortcycleprotectionenabled && unitSettings.z1_active) {
    if (!DHWFlowFollowingActive) { DHWFollowFSP = HeatPump.Status.Zone1FlowTemperatureSetpoint; }  // First tick of this run: start from the current FSP
    float Target = ControlFlowTemperature();  // The flow the FTC compares with the FSP: Zone 1 flow (THW6) with a Mixing Tank, which does not rise with the DHW flow (#95)
    // Not during a defrost: the flow falls by more than the threshold on every tick, so it would write (and pause the reads) every time, for a flow that is about to recover
    if (Target > 0 && HeatPump.Status.Defrost == 0 && cmd_queue_length == 0 && fabsf(Target - DHWFollowFSP) >= DHW_Follow_Min_Change - 0.05f) {
      HeatPump.SetFlowSetpoint(Target, HEATING_CONTROL_MODE_FLOW_TEMP, ZONE1);
      write_thermostats();
      HeatPump.Status.Zone1FlowTemperatureSetpoint = Target;  // Optimistic, the FTC is slow to report it back
      DHWFollowFSP = Target;
    }
    DHWFlowFollowingActive = true;
    DHWFollowedThisRun = true;  // Latched: this 30s timer clears DHWFlowFollowingActive, possibly before the system operation mode change is seen
  } else {
    DHWFlowFollowingActive = false;
  }
}

// Post DHW Flow Letdown. After Hot Water the flow temperature falls from the DHW temperature at a rate that depends on the installation.
// A setpoint held ABOVE the actual flow only ever holds the compressor up (the FTC chases a setpoint it can never reach), so the flow plateaus above the curve
// and the hand-back to the curve then lands more than 2.0C below the flow = outdoor unit stop. Holding the setpoint BELOW the actual flow does the opposite:
// the FTC lowers the compressor frequency and the flow comes down toward the Comp Curve, while staying inside the FTC stop band (flow > FSP + 2.0C).
// While the flow is still dropping out of DHW the (up to 30s old) flow reading is above the real flow, so the setpoint written is conservative
// (above the real flow) and the compressor is not pulled down; the letdown only bites once the flow has settled.
// Hands back to the Comp Curve as soon as flow - curve <= PostDHW_Descent_Offset, immediately if it already is when Hot Water ends.
void post_dhw_flow_follower(void) {
  if (HeatPump.Status.SystemOperationMode == 1 || HeatPump.Status.SystemOperationMode == 6) {  // Hot Water has started again, dhw_flow_follower takes over
    PostDHWTimer = false;
    return;
  }

  float Follow_FSP = ControlFlowTemperature() - PostDHW_Descent_Offset;  // Always below the actual flow
  // No FlowTempMax cap here: straight after Hot Water the actual flow can be above it, and a setpoint more than 2C below the actual flow makes the FTC stop the outdoor unit

  bool canFollow = (HeatPump.Status.HeatingControlModeZ1 == 1 && unitSettings.shortcycleprotectionenabled && unitSettings.z1_active);  // Same Fixed Flow + Active Control conditions as dhw_flow_follower

  // Hand back when the actual flow is inside the stop band of the curve (flow - curve <= PostDHW_Descent_Offset, so the curve is at or above the letdown target),
  // when not following, or at the safety cap. Writing the curve then leaves the FTC a gap of at most PostDHW_Descent_Offset, the same as it was just seeing.
  if (!canFollow || Follow_FSP <= Z1_CurveFSP || (millis() - postdhwfspdurationMillis >= PostDHW_Window_ms)) {
    PostDHWTimer = false;  // End
    Flow_Inc_Count = 0;    // Reset Flow Following Counter first: CalculateCompCurve() skips its write while it is set
    FollowOffset = 0;
    CalculateCompCurve();  // Write the Comp Curve flow setpoint back
    // CalculateCompCurve() skips its write while DHWActive is still set from the previous read cycle (0x05 is read after 0x26), and returns early in the defrost window.
    // This only runs once, so make sure the curve is written here, otherwise the FSP stays at the DHW value until the next 5 min recalculation (#95)
    if (!CurveLetdownActive && CurveLetdownNeeded()) {  // Safety cap reached with the flow still above the FTC stop band: carry on as a curve letdown
      StartCurveLetdown();
      HeatingFlowFollower();
    } else if (!CurveLetdownActive && unitSettings.z1_active && Z1_CurveFSP > 0 && fabsf(Z1_CurveFSP - HeatPump.Status.Zone1FlowTemperatureSetpoint) >= 0.05f) {
      HeatPump.SetFlowSetpoint(Z1_CurveFSP, HeatPump.Status.HeatingControlModeZ1, ZONE1);
      write_thermostats();
      HeatPump.Status.Zone1FlowTemperatureSetpoint = Z1_CurveFSP;  // Optimistic, the FTC is slow to report it back
    }
    return;
  }

  Flow_Inc_Count = 0;  // The DHW follower has already moved FSP off the curve, so the overshoot counter no longer applies (its reducer would fight this follower)
  FollowOffset = 0;
  FlowFollowingActive = false;

  // Only write on a change (flow is read in 0.5C steps) and never on top of a write that is still queued
  if (cmd_queue_length == 0 && !WriteInProgress && fabsf(Follow_FSP - HeatPump.Status.Zone1FlowTemperatureSetpoint) >= 0.25f) {
    HeatPump.SetFlowSetpoint(Follow_FSP, HEATING_CONTROL_MODE_FLOW_TEMP, ZONE1);
    write_thermostats();
    HeatPump.Status.Zone1FlowTemperatureSetpoint = Follow_FSP;  // Optimistic, the FTC is slow to report it back
  }
}


// Ends Anti-Stop flow following once the compressor has stopped. Hands Zone 1 back to the Comp Curve value when the curve is driving it, otherwise to the setpoint
// captured when following began. Z1_CurveFSP is recalculated every 5 min even while CalculateCompCurve() is blocked by Flow_Inc_Count, so it is current.
void ReleaseFlowFollowing(void) {
  if (CurveLetdownActive) {
    CurveLetdownActive = false;
    // Self-check: if this outdoor unit stops straight after a letdown write, twice, it does not tolerate the smaller margin. Use the normal one until the next reboot
    if (millis() - LetdownWriteMs < LETDOWN_STOP_WINDOW_MS && ++LetdownStops >= 2) { LetdownGapNow = LETDOWN_GAP_LOW; }
  }
  if (Flow_Inc_Count == 0) { return; }
  float RestoreFSP = unitSettings.z1_active ? Z1_CurveFSP : FlowTemp_Target;
  if (RestoreFSP > 0) {                                                                 // Never write a zero/unset setpoint back to the FTC
    HeatPump.SetFlowSetpoint(RestoreFSP, HeatPump.Status.HeatingControlModeZ1, ZONE1);  // Need to avoid overwriting by onboard weather curve..
    write_thermostats();
    HeatPump.Status.Zone1FlowTemperatureSetpoint = RestoreFSP;  // Optimistic, the FTC is slow to report it back
  }
  Flow_Inc_Count = 0;  // Reset the Flow Temp Incrementer
  FollowOffset = 0;
  FlowFollowingActive = false;
}


// ===================================================================================================================================
// Floor-aware Anti-Stop Flow Following (7.1.3)
//
// Logged data (Ecodan, Nov 2025 - Nov 2026) showed:
//  - The compressor has a minimum (floor) frequency set by outdoor temperature (and operating mode), not by flow temperature or FSP.
//    The floor and its OAT thresholds differ between models, and some compressors reduce to 16Hz, so it is learned per unit, not assumed.
//  - At the floor the output is fixed, so the flow rises until the emitters can pass it (mean water temp ~12-13K above room),
//    whatever the FSP. An FSP below that point only decides when the +2.0C rule stops the outdoor unit.
//  - The FTC steps the frequency up mainly when flow drops to or below FSP: ~30+/h at flow <= FSP, ~4/h at flow = FSP,
//    ~1/h at +0.5C, ~0.7/h at +1.0C, ~0.3/h at +1.5C.
//  - The outdoor unit also stops well inside the +2.0C rule (Dec 2026, one unit, curve drops aside): 1 in 244h with the flow under 0.95C above FSP, 0.34/h at 1.0C, 1.3/h at 1.5C.
//    So following holds FSP 0.7C below the flow (1.0C before 7.2.0 / 1.6.2).
// ===================================================================================================================================

int OATBucket(float oat) {
  int b = (int)floorf(oat) + 20;  // floorf: 4.9C -> bucket of 4C, 5.0C -> bucket of 5C (Ecodan thresholds observed on whole degrees)
  if (b < 0) { b = 0; }
  if (b > FLOOR_BUCKETS - 1) { b = FLOOR_BUCKETS - 1; }
  return b;
}

// Learned floor for an outdoor temperature, 0 = unknown.
// Floors never rise as it gets warmer, so a lower floor learned in a colder bucket shows this bucket's value is still too high
// and is used instead (errs low = AtFloor less often = the 7.1.2 behaviour).
int EffectiveFloorHz(float oat) {
  int b = OATBucket(oat);
  if (FloorHz[b] == 0) { return 0; }
  int best = FloorHz[b];
  for (int k = 0; k < b; k++) {
    if (FloorHz[k] > 0 && FloorHz[k] < best) { best = FloorHz[k]; }
  }
  return best;
}

void LoadFloorTable(void) {
  File f = LittleFS.open(FloorTableFile, "r");
  if (!f) { return; }  // Nothing learned yet
  size_t size = f.size();
  if (size == (size_t)FLOOR_BUCKETS) {
    f.read(FloorHz, FLOOR_BUCKETS);
  } else if (size == (size_t)(FLOOR_BUCKETS * 2)) {  // 7.1.3 beta format (floor + run count): keep only the floors that were confirmed (3+ runs)
    uint8_t seen[FLOOR_BUCKETS];
    f.read(FloorHz, FLOOR_BUCKETS);
    f.read(seen, FLOOR_BUCKETS);
    for (int i = 0; i < FLOOR_BUCKETS; i++) {
      if (seen[i] < 3) { FloorHz[i] = 0; }
    }
    FloorTableDirty = true;  // Rewritten in the new format at the first save
  }
  f.close();
}

void SaveFloorTable(void) {
  File f = LittleFS.open(FloorTableFile, "w");
  if (!f) { return; }
  f.write(FloorHz, FLOOR_BUCKETS);
  f.close();
  FloorTableDirty = false;
  FloorTableSavedMs = millis();
}

// Called once per completed FTC read. Records the lowest heating frequency held for 5 min, after the first 15 min of a run,
// away from defrost, per 1C outdoor bucket. Nothing is assumed about the value (16Hz compressors included): the 16Hz start step
// lasts seconds and the start ramp is excluded by the 15 min rule, so only a genuinely held 16Hz is learned.
// The outdoor bucket must also be unchanged for the whole hold: the outdoor sensor can flip between two readings, and a hold
// must not be credited to the neighbouring bucket. A bucket's floor is only ever lowered, and a write happens only when it is.
void LearnFloor(void) {
  static int heldHz = -1;
  static int heldBucket = -1;
  static unsigned long heldSinceMs = 0;

  int hz = (int)HeatPump.Status.CompressorFrequency;
  int bNow = OATBucket(HeatPump.Status.OutsideTemperature);  // The FTC switches floor on its own instantaneous OAT, not OAT_average
  if (hz != heldHz || bNow != heldBucket) {                  // Frequency or outdoor bucket changed: restart the hold
    heldHz = hz;
    heldBucket = bNow;
    heldSinceMs = millis();
  } else {
    unsigned long runSeconds = (millis() / 1000) - CompressorStopStartTimer[1];
    bool steady = (HeatPump.Status.SystemOperationMode == 2) && (HeatPump.Status.HeatCool == 0)  // Space heating only, DHW has its own higher floor
                  && (HeatPump.Status.Defrost == 0) && !inDefrostWindow
                  && (hz >= FLOOR_MIN_VALID_HZ) && (hz <= 255)
                  && (runSeconds >= FLOOR_LEARN_RUN_S)
                  && (millis() - heldSinceMs >= FLOOR_LEARN_HOLD_MS);
    if (steady && (FloorHz[heldBucket] == 0 || hz < FloorHz[heldBucket])) {  // New lowest floor for this bucket
      FloorHz[heldBucket] = (uint8_t)hz;
      FloorTableDirty = true;
    }
  }

  FloorHzNow = EffectiveFloorHz(HeatPump.Status.OutsideTemperature);
  AtFloorNow = (FloorHzNow > 0 && hz > 0 && hz <= FloorHzNow);

  if (FloorTableDirty && (FloorTableSavedMs == 0 || millis() - FloorTableSavedMs >= FLOOR_SAVE_INTERVAL_MS)) { SaveFloorTable(); }
}

// Flow temperature the FTC compares with the Zone 1 flow setpoint, used by the short cycle protection / flow following comparisons.
// With a Mixing Tank (SW2-6) on a single zone system the FTC controls on the Zone 1 flow sensor, downstream of the tank, not the heater output.
// Falls back to the heater output if the Zone 1 flow reading is not available (0). No Mixing Tank, or 2 Zone: heater output as before.
float ControlFlowTemperature(void) {
  if (HeatPump.Status.HasMixingTank && !HeatPump.Status.Has2Zone && HeatPump.Status.Zone1FlowTemperature > 0) {
    return HeatPump.Status.Zone1FlowTemperature;
  }
  return HeatPump.Status.HeaterOutputFlowTemperature;
}

// Room temperature + setpoint used by the floor-run stop, from the same source as Room Influence
bool GetZ1Room(float& room, float& setpoint) {
  if (unitSettings.z1_use_local_sensor) {
    room = HeatPump.Status.Zone1Temperature;
    setpoint = HeatPump.Status.Zone1TemperatureSetpoint;
  } else {
    room = unitSettings.z1_room_temperature;
    setpoint = unitSettings.z1_room_setpoint;
  }
  return (room > 0 && setpoint > 0);  // Not saved, 0 until supplied after a reboot
}

// Zone 1 heating in fixed flow with the outdoor unit running and Short Cycle Protection on: the conditions for anti-stop flow following and the curve letdown
bool HeatingFollowGate(void) {
  return HeatPump.Status.HasAnsweredDips && HeatPump.Status.CompressorFrequency > 0 && HeatPump.Status.Zone1FlowTemperatureSetpoint > 0
         && (HeatPump.Status.SystemOperationMode == 2 || HeatPump.Status.SystemOperationMode == 3)
         && HeatPump.Status.HeatCool == 0 && HeatPump.Status.HeatingControlModeZ1 == 1
         && unitSettings.shortcycleprotectionenabled && !PostDHWTimer;
}

// True when writing the Comp Curve now would leave the flow close to, or past, the FTC's +2.0C stop. Small curve changes are not affected.
bool CurveLetdownNeeded(void) {
  if (!HeatingFollowGate() || !unitSettings.z1_active || Z1_CurveFSP <= 0 || FloorRunEnded) { return false; }  // Floor run ended: the stop is wanted
  return (HeatPump.Status.Zone1FlowTemperatureSetpoint - Z1_CurveFSP >= LETDOWN_MIN_DROP - 0.05f)
         && (ControlFlowTemperature() - Z1_CurveFSP > FOLLOW_MARGIN + 0.05f);
}

void StartCurveLetdown(void) {
  CurveLetdownActive = true;
  Flow_Inc_Count = 1;  // Blocks the Comp Curve write, as anti-stop following does. HeatingFlowFollower() tracks the curve until the letdown ends
  LetdownStartFSP = HeatPump.Status.Zone1FlowTemperatureSetpoint;
  LetdownLowest = 0;  // Set on the first pass
  LetdownStartMs = LetdownProgressMs = millis();
  DEBUG_PRINTLN(F("Curve letdown started"));
}

// Anti-Stop flow following for Zone 1, heating, fixed flow. Called once per completed FTC read (after LearnFloor), and from loop() on each new higher flow temperature.
// Writes an absolute FSP target (flow - FOLLOW_MARGIN) between the base (curve, or the user's FSP when the curve is off) and a ceiling:
//   - not at floor: base + max_flow_overshoot (as 7.1.2), so the FTC is still pushed to reduce frequency
//   - at the learned floor with floor_allowance > max_flow_overshoot: base + floor_allowance (max FlowTempMax), so the flow can reach
//     the emitter balance point instead of being stopped by the +2.0C rule
//   - left the floor mid-run: the ceiling never pulls the FSP down (that alone would stop the outdoor unit), it only stops further rises
// Flow_Inc_Count keeps its 7.1.2 meaning for the rest of the code: > 0 while following (blocks CalculateCompCurve writes,
// ReleaseFlowFollowing at the compressor stop hands back to the base).
void HeatingFlowFollower(void) {
  if (!HeatingFollowGate()) {
    FollowLowReads = 0;
    if (CurveLetdownActive && HeatPump.Status.CompressorFrequency > 0) {  // Hot water, mode change, switched off... A compressor stop is left to ReleaseFlowFollowing()
      CurveLetdownActive = false;
      Flow_Inc_Count = 0;  // Let the Comp Curve write again
      FollowOffset = 0;
      FlowFollowingActive = false;
    }
    return;
  }

  // Highest flow of the last 90 - 180s
  const float FlowRead = ControlFlowTemperature();
  if (millis() - FlowHighMs >= 90000) {
    FlowHighPrev = (millis() - FlowHighMs >= 180000) ? FlowRead : FlowHighNow;  // Stale (not called for a while): start again
    FlowHighNow = FlowRead;
    FlowHighMs = millis();
  } else if (FlowRead > FlowHighNow) {
    FlowHighNow = FlowRead;
  }
  if (cmd_queue_length > 0 || WriteInProgress) { return; }  // Never stack writes or work from a setpoint the FTC has not acknowledged

  static float FollowBase = 0;  // FSP following started from (as 7.1.2: offsets and the overshoot cap are counted from here)

  float flow = ControlFlowTemperature();
  float fsp = HeatPump.Status.Zone1FlowTemperatureSetpoint;
  if (Flow_Inc_Count == 0) { FlowTemp_Target = fsp; }  // Not following: the current FSP is the user's target (restored when the curve is off)
  float base = unitSettings.z1_active ? Z1_CurveFSP : FlowTemp_Target;
  if (base <= 0) { return; }
  // Not following: start from the current FSP if it is above the curve (a pending curve drop stays CalculateCompCurve's job, as 7.1.2).
  // Following: a curve rise lifts the base, a curve drop does not.
  // Curve letdown: the base is the curve itself, up or down.
  if (CurveLetdownActive) {
    FollowBase = base;
  } else if (Flow_Inc_Count == 0) {
    FollowBase = (fsp > base) ? fsp : base;
  } else if (base > FollowBase) {
    FollowBase = base;
  }
  float err = flow - fsp;
  bool floorMode = (unitSettings.floor_allowance > unitSettings.max_flow_overshoot);

  // Floor run ends once the room is satisfied: drop back to the base, the FTC stops on its +2.0C rule. Latched until the next start
  if (floorMode && AtFloorNow && !FloorRunEnded) {
    float room, roomsp;
    if (GetZ1Room(room, roomsp) && room >= roomsp + unitSettings.room_stop_hyst) {
      FloorRunEnded = true;
      DEBUG_PRINTLN(F("Floor run ended: room satisfied"));
    }
  }

  // Curve letdown: finished once the flow is back in the normal following range of the curve, or handed over to normal following when the flow has stopped falling
  const float FlowHigh = (FlowHighPrev > FlowHighNow) ? FlowHighPrev : FlowHighNow;
  bool letdownDone = false;
  bool letdownTimeout = false;
  if (CurveLetdownActive) {
    if (LetdownLowest <= 0) { LetdownLowest = FlowHigh; }
    if (FlowHigh <= LetdownLowest - 0.45f) {
      LetdownLowest = FlowHigh;
      LetdownProgressMs = millis();
    }
    letdownTimeout = (millis() - LetdownProgressMs >= LETDOWN_STALL_MS) || (millis() - LetdownStartMs >= LETDOWN_MAX_MS);
    letdownDone = (FlowHigh - base <= FOLLOW_MARGIN + 0.05f);
    if (letdownDone) { letdownTimeout = false; }
    if (letdownDone || letdownTimeout || FloorRunEnded) {
      CurveLetdownActive = false;
      DEBUG_PRINTLN(letdownTimeout ? F("Curve letdown timed out, normal following") : F("Curve letdown finished"));
    }
  }

  // Ceiling
  float ceiling = FollowBase + unitSettings.max_flow_overshoot;
  if (CurveLetdownActive && LetdownStartFSP + unitSettings.max_flow_overshoot > ceiling) {
    ceiling = LetdownStartFSP + unitSettings.max_flow_overshoot;  // Counted from the old setpoint until the letdown ends
  }
  if (FloorRunEnded) {
    ceiling = base;
  } else if (floorMode && AtFloorNow) {
    float floorCeiling = FollowBase + unitSettings.floor_allowance;
    if (HeatPump.Status.FlowTempMax > 0) {
      float maxAllowed = (HeatPump.Status.FlowTempMax > ceiling) ? HeatPump.Status.FlowTempMax : ceiling;  // The extension stops at FlowTempMax, the normal overshoot is unchanged
      if (floorCeiling > maxAllowed) { floorCeiling = maxAllowed; }
    }
    if (floorCeiling > ceiling) { ceiling = floorCeiling; }
  } else if (fsp > ceiling && !letdownTimeout) {
    ceiling = fsp;  // Left the floor with the FSP above the normal cap: hold, do not pull it down
  }

  // Fast rise (compressor start, or the water flow rate drops): 1.0C in one reading, or a second 0.5C step within 10s. Only true when called from loop(),
  // which updates FlowTemp_Last after the call
  static float RiseFlow = 0;
  static unsigned long RiseMs = 0;
  bool fastRise = false;
  if (flow > FlowTemp_Last) {
    fastRise = (flow - FlowTemp_Last >= 0.95f) || (flow > RiseFlow && millis() - RiseMs < 10000);
    RiseFlow = flow;
    RiseMs = millis();
  }

  // Target
  float target = fsp;
  if (FloorRunEnded) {
    target = base;
  } else if (fastRise) {  // No time for steps: go above the flow
    target = flow + FOLLOW_FAST_LEAD;
    FollowLowReads = 0;
  } else if (CurveLetdownActive) {
    // Follow the highest recent flow down, one sensor step at a time. 0.7C slows the compressor as well as a larger gap, without the stops logged from 1.0C.
    const float gap = LetdownGapNow;
    const float follow = FlowHigh - gap;
    if (HeatPump.Status.Defrost != 0) {
      target = fsp;  // The flow is about to fall by itself
    } else if (err >= LetdownGapNow + 0.45f) {
      target = flow - gap;  // Flow a sensor step higher: move up with it
    } else if (follow <= fsp - 0.45f || (fsp > base && follow <= base)) {
      target = follow;  // Raised to the curve below if it is lower
    }
    FollowLowReads = 0;
  } else if (letdownDone) {
    target = base;
  } else if (letdownTimeout) {
    target = fsp;  // Keep running where it is, unless that is above the user's Max Flow Overshoot
  } else if (err >= FOLLOW_STEP_UP_ERR - 0.05f) {  // Approaching the +2.0C stop: follow up
    target = flow - FOLLOW_MARGIN;
    FollowLowReads = 0;
  } else if (err <= FOLLOW_STEP_DOWN_ERR + 0.05f && fsp > FollowBase + 0.05f) {  // Flow eased: follow down before it reaches the FSP (2 reads, writes are disruptive)
    if (++FollowLowReads >= 2) {
      target = flow - FOLLOW_MARGIN;
      FollowLowReads = 0;
    }
  } else {
    FollowLowReads = 0;
  }
  if (target > ceiling) { target = ceiling; }
  if (FloorRunEnded) {
    if (target < base) { target = base; }
  } else if (target < FollowBase) {
    target = FollowBase;  // Never below where following started / the curve (a curve rise mid-run is applied here)
  }
  target = roundToOneDecimal(target);

  // The last 0.1 - 0.2C down to the base is written too: left above it, following never ends, and a later curve drop is held back until the compressor stops
  const bool backToBase = (!CurveLetdownActive && target <= FollowBase + 0.05f && fsp > target + 0.05f);
  const bool upToCeiling = (target >= ceiling - 0.05f && fsp < target - 0.05f);  // Same for the last step up, so all of Max Flow Overshoot can be used
  if (fabsf(target - fsp) >= 0.25f || backToBase || upToCeiling) {
    HeatPump.SetFlowSetpoint(target, HeatPump.Status.HeatingControlModeZ1, ZONE1);  // Need to avoid overwriting by onboard weather curve..
    write_thermostats();
    HeatPump.Status.Zone1FlowTemperatureSetpoint = target;  // Optimistic, the FTC is slow to report it back
    fsp = target;
    if (CurveLetdownActive) { LetdownWriteMs = millis(); }
  }

  FollowOffset = fsp - FollowBase;
  if (FollowOffset < 0.05f) { FollowOffset = 0; }
  Flow_Inc_Count = (FollowOffset > 0) ? (int)ceilf(FollowOffset / 0.5f) : (CurveLetdownActive ? 1 : 0);
  FlowFollowingActive = (Flow_Inc_Count > 0);
}


void CalculateCompCurve(void) {
  DEBUG_PRINTLN("Performing Compensation Curve Calculation");
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, unitSettings.CompCurve);
  if (error) {
    DEBUG_PRINT("Failed to read: ");
    DEBUG_PRINTLN(error.c_str());
  } else {
    // Read the Active Status First
    unitSettings.z1_active = doc["zone1"]["active"];  // Transfer JSON to Struct Bool
    unitSettings.z2_active = doc["zone2"]["active"];
    //if (!unitSettings.z1_active && !unitSettings.z2_active) { return; }  // Only calculates (saves time, if mode enabled)
    //else{
    {
      // Continue to unpack the JSON document into unitSettings for the other saved parameters from the save file
      unitSettings.z1_manual_offset = doc["zone1"]["manual_offset"];
      unitSettings.z1_wind_offset = doc["zone1"]["wind_offset"];
      unitSettings.z1_temp_offset = doc["zone1"]["temp_offset"];
      unitSettings.z2_manual_offset = doc["zone2"]["manual_offset"];
      unitSettings.z2_wind_offset = doc["zone2"]["wind_offset"];
      unitSettings.z2_temp_offset = doc["zone2"]["temp_offset"];
      unitSettings.use_local_outdoor = doc["use_local_outdoor"];
      unitSettings.max_flow_overshoot = doc["max_flow_overshoot"];
      unitSettings.floor_allowance = doc["floor_allowance"] | 0.0f;  // Missing in pre 7.1.3 saved curves = off
      unitSettings.room_stop_hyst = doc["room_stop_hyst"] | 0.5f;
      unitSettings.fixedlockoutduration = doc["fixedlockoutduration"];
      unitSettings.z1_room_influence_active = doc["zone1"]["room_influence_active"];  // Room Influence state survives a reboot (missing key = off)
      unitSettings.z1_use_local_sensor = doc["zone1"]["use_local_tsensor"];
      unitSettings.z2_room_influence_active = doc["zone2"]["room_influence_active"];
      unitSettings.z2_use_local_sensor = doc["zone2"]["use_local_tsensor"];


      float OutsideAirTemperature = 0;

      // The cloud temperature is only used once one has been received since boot (it starts at 0, which is not a measurement). Until then the local sensor is used.
      if (!unitSettings.use_local_outdoor && unitSettings.cloud_outdoor_valid && (MQTTClient1.connected() || MQTTClient2.connected())) {  // Determine Outdoor Temperature Input
        OutsideAirTemperature = unitSettings.cloud_outdoor;
      } else {
        if (inDefrostWindow) {  // To allow sensor to stabilise after influence from the defrost
          DEBUG_PRINTLN("Skipping due to Defrost...");
          return;  // If currently defrosting or less than 6 minutes post-defrost skip re-calculation
        }
        if (OAT_isFull) {
          OutsideAirTemperature = OAT_average;
        } else {
          OutsideAirTemperature = HeatPump.Status.OutsideTemperature;  // Set the OAT as the local heat pump figure
        }
      }

      int z1_points = doc["base"]["zone1"]["curve"].size() - 1;                            // How many points are there specified on the curve
      for (int i = 0; i <= z1_points; i++) {                                               // Iterate through the points
        float tmp_o_1 = doc["base"]["zone1"]["curve"][i]["outside"];                       // Outside Temperature for this point
        if ((i == 0) && (OutsideAirTemperature <= tmp_o_1)) {                              // On the first point, this determines the Maximum Flow Temp
          Z1_CurveFSP = doc["base"]["zone1"]["curve"][i]["flow"];                          // Set to Max Flow Temp
        } else if ((i == z1_points) && (OutsideAirTemperature >= tmp_o_1)) {               // The last point determines the Minimum Flow Temp
          Z1_CurveFSP = doc["base"]["zone1"]["curve"][i]["flow"];                          // Set to Min Flow Temp
        } else {                                                                           // Intermediate Flow Points are calculated
          float tmp_o_2 = doc["base"]["zone1"]["curve"][i + 1]["outside"];                 // Outside Temperature of the next point (warmer)
          if ((OutsideAirTemperature >= tmp_o_1) && (OutsideAirTemperature <= tmp_o_2)) {  // Validate the current outside temp value is in the correct range between points
            float y1 = doc["base"]["zone1"]["curve"][i + 1]["flow"];                       // Calculate the slope using the formula: m = (y2 - y1) / (x2 - x1)
            float y2 = doc["base"]["zone1"]["curve"][i]["flow"];                           //
            float z1_delta_y = y2 - y1;                                                    // y2-y1
            float z1_delta_x = tmp_o_1 - tmp_o_2;                                          // x2-x1
            float z1_m = 0;                                                                //
            if (z1_delta_x != 0) { z1_m = z1_delta_y / z1_delta_x; }                       // Prevent Div by 0          m = y2-y1 / x2-x1
            float z1_c = y2 - (z1_m * tmp_o_1);                                            // c = y-mx at point
            Z1_CurveFSP = (z1_m * OutsideAirTemperature) + z1_c;                           // y = mx+c
          }
        }
      }

      int z2_points = doc["base"]["zone2"]["curve"].size() - 1;  // How many points are there specified on the curve
      for (int i = 0; i <= z2_points; i++) {
        float tmp_o_1 = doc["base"]["zone2"]["curve"][i]["outside"];
        if ((i == 0) && (OutsideAirTemperature <= tmp_o_1)) {  // Max Flow Temp
          Z2_CurveFSP = doc["base"]["zone2"]["curve"][i]["flow"];
        } else if ((i == z2_points) && (OutsideAirTemperature >= tmp_o_1)) {  // Min Flow Temp
          Z2_CurveFSP = doc["base"]["zone2"]["curve"][i]["flow"];
        } else {
          float tmp_o_2 = doc["base"]["zone2"]["curve"][i + 1]["outside"];
          if ((OutsideAirTemperature >= tmp_o_1) && (OutsideAirTemperature <= tmp_o_2)) {
            float y1 = doc["base"]["zone2"]["curve"][i + 1]["flow"];  // Calculate the slope using the formula: m = (y2 - y1) / (x2 - x1)
            float y2 = doc["base"]["zone2"]["curve"][i]["flow"];
            float z2_delta_y = y2 - y1;
            float z2_delta_x = tmp_o_1 - tmp_o_2;
            float z2_m = 0;                                           //
            if (z2_delta_x != 0) { z2_m = z2_delta_y / z2_delta_x; }  // Prevent Div by 0          m = y2-y1 / x2-x1
            float z2_c = y2 - (z2_m * tmp_o_1);                       // c = y-mx
            Z2_CurveFSP = (z2_m * OutsideAirTemperature) + z2_c;      // y = mx+c
          }
        }
      }
    }

    // Apply Room Influence
    float Z1_Room_Offset = 0;
    float Z2_Room_Offset = 0;

    if (unitSettings.z1_room_influence_active) {
      if (unitSettings.z1_use_local_sensor) {
        unitSettings.z1_room_temperature = HeatPump.Status.Zone1Temperature;
        unitSettings.z1_room_setpoint = HeatPump.Status.Zone1TemperatureSetpoint;
      }
      // Room temperature and setpoint are not saved, so after a reboot they are 0 until Home Assistant (webhook/MQTT) or the FTC supplies them.
      // Only apply the offset once both are present, otherwise one of them being 0 looks like a huge error (e.g. 21C setpoint = +31C flow)
      if (unitSettings.z1_room_temperature > 0 && unitSettings.z1_room_setpoint > 0) {
        Z1_Room_Offset = calculateRoomInfluence(unitSettings.z1_room_temperature, unitSettings.z1_room_setpoint, 1.5);
      }
    }
    if (unitSettings.z2_room_influence_active && unitSettings.z2_active && HeatPump.Status.Has2Zone && !HeatPump.Status.Simple2Zone) {
      if (unitSettings.z2_use_local_sensor) {
        unitSettings.z2_room_temperature = HeatPump.Status.Zone2Temperature;
        unitSettings.z2_room_setpoint = HeatPump.Status.Zone2TemperatureSetpoint;
      }
      if (unitSettings.z2_room_temperature > 0 && unitSettings.z2_room_setpoint > 0) {  // As Zone 1, wait until both values are present
        Z2_Room_Offset = calculateRoomInfluence(unitSettings.z2_room_temperature, unitSettings.z2_room_setpoint, 1.5);
      }
    }

    // Apply Post Calculation Offsets to Calculated Curve Flow Setpoint
    Z1_CurveFSP = roundToOneDecimal(Z1_CurveFSP + Z1_Room_Offset + unitSettings.z1_wind_offset + unitSettings.z1_temp_offset + unitSettings.z1_manual_offset);
    Z2_CurveFSP = roundToOneDecimal(Z2_CurveFSP + Z2_Room_Offset + unitSettings.z2_wind_offset + unitSettings.z2_temp_offset + unitSettings.z2_manual_offset);

    // Apply Clamping based on FTC Settings For Min/Max Flow Temperature
    if (Z1_CurveFSP > HeatPump.Status.FlowTempMax) { Z1_CurveFSP = HeatPump.Status.FlowTempMax; }  // Protect UFH from high temp
    if (Z2_CurveFSP > HeatPump.Status.FlowTempMax) { Z2_CurveFSP = HeatPump.Status.FlowTempMax; }
    //if (Z1_CurveFSP < HeatPump.Status.FlowTempMin) { Z1_CurveFSP = HeatPump.Status.FlowTempMin; }   // Removed due to Cooling

    // Write the Flow Setpoints to Heat Pump. The curve is in 0.1C steps: compared with a tolerance, so a value the FTC reports back slightly differently is not rewritten every 5 min (#99)
    if (unitSettings.z1_active && !PostDHWTimer && Flow_Inc_Count == 0 && HeatPump.Status.DHWActive != 1 && fabsf(Z1_CurveFSP - HeatPump.Status.Zone1FlowTemperatureSetpoint) >= 0.05f) {  // Not during the post DHW follow window
      if (CurveLetdownNeeded()) {
        StartCurveLetdown();  // Writing the curve now would stop the outdoor unit: let the flow down to it first
        HeatingFlowFollower();
      } else {
        HeatPump.SetFlowSetpoint(Z1_CurveFSP, HeatPump.Status.HeatingControlModeZ1, ZONE1);
        write_thermostats();
        HeatPump.Status.Zone1FlowTemperatureSetpoint = Z1_CurveFSP;
      }
    }
    if (unitSettings.z2_active && HeatPump.Status.Has2Zone && !HeatPump.Status.Simple2Zone && fabsf(Z2_CurveFSP - HeatPump.Status.Zone2FlowTemperatureSetpoint) >= 0.05f) {  // User must have Complex 2 zone to set different flow temp in different zones
      HeatPump.SetFlowSetpoint(Z2_CurveFSP, HeatPump.Status.HeatingControlModeZ2, ZONE2);
      write_thermostats();
      HeatPump.Status.Zone2FlowTemperatureSetpoint = Z2_CurveFSP;
    }
    if (HeatPump.PrevConnected) { CompCurveReport(); }  // Publish only for A2W
  }
}

float calculateRoomInfluence(float actual, float setpoint, float gain) {
  float error = setpoint - actual;
  return error * gain;
}

void ModifyCompCurveState(int Zone, bool Active, int ModType, float Value) {
  // Mod Types: 1 = Activate, 2 = manual_offset, 3 = temp_offset, 4 = wind_offset, 5 = use_local_outdoor, 6 = max_flow_overshoot, 7 = fixed lockout duration, 8 = room_influence_active, 9 = use_local_tsensor, 10 = floor_allowance, 11 = room_stop_hyst
  JsonDocument local_stored_doc;                                                           // Variable for the locally decoded JSON
  DeserializationError error = deserializeJson(local_stored_doc, unitSettings.CompCurve);  // Unpack the local stored JSON document
  if (error) {
    DEBUG_PRINT("Failed to read: ");
    DEBUG_PRINTLN(error.c_str());
  } else {
    String target_zone;
    if (Zone == 1) {
      target_zone = "zone1";
    } else if (Zone == 2) {
      target_zone = "zone2";
    }

    if (ModType == 1) {
      local_stored_doc[target_zone]["active"] = Active;
    } else if (ModType == 2) {
      local_stored_doc[target_zone]["manual_offset"] = Value;
    } else if (ModType == 3) {
      local_stored_doc[target_zone]["temp_offset"] = Value;
    } else if (ModType == 4) {
      local_stored_doc[target_zone]["wind_offset"] = Value;
    } else if (ModType == 5) {
      local_stored_doc["use_local_outdoor"] = Active;
    } else if (ModType == 6) {
      local_stored_doc["max_flow_overshoot"] = Value;
    } else if (ModType == 7) {
      local_stored_doc["fixedlockoutduration"] = Value;
    } else if (ModType == 8) {
      local_stored_doc[target_zone]["room_influence_active"] = Active;
    } else if (ModType == 9) {
      local_stored_doc[target_zone]["use_local_tsensor"] = Active;
    } else if (ModType == 10) {
      local_stored_doc["floor_allowance"] = Value;
    } else if (ModType == 11) {
      local_stored_doc["room_stop_hyst"] = Value;
    }
  }
  local_stored_doc.shrinkToFit();
  serializeJson(local_stored_doc, unitSettings.CompCurve);  // Repack the JSON
  shouldSaveConfig = true;                                  // Write the data to onboard JSON file so if device reboots it is saved
}

void syncCurrentTime() {
  // Update the ESP clock from the FTC
  time_t epochTime = mktime(&HeatPump.Status.DateTimeStamp);  // Convert to epoch

  if (epochTime != (time_t)(-1)) {
    struct timeval tv;
    tv.tv_sec = epochTime;
    tv.tv_usec = 0;
    if (settimeofday(&tv, nullptr) == 0) {
      DEBUG_PRINTLN("Time set successfully from FTC");
    } else {
      DEBUG_PRINTLN("Error setting time from FTC");
    }
  } else {
    DEBUG_PRINTLN("Error converting time from");
  }

  HeatPump.Status.SyncTime = false;
  return;
}

void printCurrentTime() {
  time_t now;
  struct tm timeinfo;
  char TimeBuffer[32];

  time(&now);
  localtime_r(&now, &timeinfo);

  strftime(TimeBuffer, sizeof(TimeBuffer), "%F %T -> ", &timeinfo);
  DEBUG_PRINT(TimeBuffer);
}

void MQTTWriteReceived(String message, int MsgNumber) {
  DEBUG_PRINTLN(message);
  WriteInProgress = true;  // Wait For OK
}


bool getOATRunningAverage(float newOAT) {
  OAT_total -= OAT_readings[OAT_readIndex];
  OAT_readings[OAT_readIndex] = newOAT;
  OAT_total += newOAT;
  OAT_readIndex++;

  if (OAT_readIndex >= OAT_Window_Size) {
    OAT_readIndex = 0;
    OAT_isFull = true;
    OAT_total = 0;  // Re-sum once per window so float rounding in the running total cannot accumulate
    for (int i = 0; i < OAT_Window_Size; i++) { OAT_total += OAT_readings[i]; }
  }

  if (OAT_isFull) {
    OAT_average = (float)OAT_total / OAT_Window_Size;
    return true;
  }

  return false;
}



// delivered: false = consumed side (modes 0-2), true = delivered side (modes 3-5)
// mode: slot in cumulativeEnergyToday, or -1 when that side is idle (timestamp still advances, nothing is added)
void updateEnergyMeter(double currentPowerKW, int mode, bool delivered) {
  unsigned long* lastTimestamp = delivered ? &lastDeliveredEnergyTimestamp : &lastConsumedEnergyTimestamp;

  unsigned long currentTime = millis();
  bool firstCall = (*lastTimestamp == 0);  // Nothing to measure from yet (first pass after boot)
  unsigned long durationMs = currentTime - *lastTimestamp;
  *lastTimestamp = currentTime;  // Always advance, even when idle, so a sample never spans an idle gap

  if (firstCall || mode < 0 || mode > 5) { return; }                     // First pass, or this side is idle
  if (durationMs == 0 || durationMs > ENERGY_MAX_SAMPLE_MS) { return; }  // Skip a stalled/stale interval rather than integrating over it

  // (1000ms * 60s * 60m) = 3,600,000
  double durationHours = (double)durationMs / 3600000.0;
  cumulativeEnergyToday[mode] += (currentPowerKW * durationHours);
}

#ifdef ESP32  // Define the M5Stack AtomS3

void CheckForOTAUpdates(void) {
  printCurrentTime();
  DEBUG_PRINT(F("Checking for Firmware Updates..."));

  if (http.begin(F("https://witty.house/ecodanbridge/update.json"), ISGR_root_ca)) {  //HTTPS
    int httpCode = http.GET();

    if (httpCode == HTTP_CODE_OK) {
      DEBUG_PRINTLN(F(" OK"));  // HTTP header has been sent and Server response header has been handled
      String payload = http.getString();

      JsonDocument doc;
      deserializeJson(doc, payload);
      String tv = doc["version"];
      LatestFirmwareVersion = tv;
    } else {  // httpCode will be negative on error
      DEBUG_PRINT(F(" Failed - Error: "));
      DEBUG_PRINT(httpCode);
      DEBUG_PRINTLN(http.errorToString(httpCode));
    }

    http.end();
  } else {
    // http.begin() failing here often points to DNS or CA validation issues.
    DEBUG_PRINTLN("FAILURE (http.begin() returned null or false).");
    DEBUG_PRINTLN("Possible causes: Incorrect CA, DNS error, or WiFi issue.");
  }
}

void InstallOTAUpdates(void) {
  DEBUG_PRINT(F("Starting Update - Downloading from "));                                                                                    // Publish the update in progress status
  update_in_progress = true;                                                                                                                // Set the flag for discovery again
  UpdateReport();                                                                                                                           // Publish that an update has started
  static String TargetURL;  // The download task keeps a pointer to this text, so it must outlive this function
  TargetURL = "https://witty.house/ecodanbridge/ECODAN_Bridge_" + OTADeviceType + "_v" + LatestFirmwareVersion + Language + ".bin";  // Form the Target URL
  DEBUG_PRINTLN(TargetURL);                                                                                                                 // Print Target Download URL
  HttpsOTA.begin(TargetURL.c_str(), ISGR_root_ca);                                                                                          // Begin the update
}


void HttpEvent(HttpEvent_t* event) {
  switch (event->event_id) {
    case HTTP_EVENT_ERROR: DEBUG_PRINTLN("Http Event Error"); break;
    case HTTP_EVENT_ON_CONNECTED: DEBUG_PRINTLN("Http Event On Connected"); break;
    case HTTP_EVENT_HEADER_SENT: DEBUG_PRINTLN("Http Event Header Sent"); break;
    case HTTP_EVENT_ON_HEADER:
      DEBUG_PRINT("Http Event On Header, key=");
      DEBUG_PRINT(event->header_key);
      DEBUG_PRINT(" value=");
      DEBUG_PRINTLN(event->header_value);
      break;
    case HTTP_EVENT_ON_DATA: break;
    case HTTP_EVENT_ON_FINISH: DEBUG_PRINTLN("Http Event On Finish"); break;
    case HTTP_EVENT_DISCONNECTED: DEBUG_PRINTLN("Http Event Disconnected"); break;
    case HTTP_EVENT_REDIRECT: DEBUG_PRINTLN("Http Event Redirect"); break;
  }
}
#endif


#if defined(ESP32) && !defined(ARDUINO_WT32_ETH01)
// A roam locks the WiFi settings to one AP (BSSID + channel), and the ESP32 saves those settings to flash. WiFi.persistent(false) does not prevent that: it is
// only read when the WiFi driver starts. So the lock is taken out of the saved settings again, once connected and at boot. The connection itself is not affected.
// Returns false if the settings could not be read or written (e.g. a connection attempt is in progress).
bool ClearSavedAPLock(void) {
  wifi_config_t conf;
  if (esp_wifi_get_config(WIFI_IF_STA, &conf) != ESP_OK) { return false; }
  if (conf.sta.ssid[0] == 0) { return true; }                                                                                    // No WiFi saved
  if (!conf.sta.bssid_set && conf.sta.channel == 0 && conf.sta.scan_method == WIFI_ALL_CHANNEL_SCAN) { return true; }  // Nothing to change, so no flash write
  conf.sta.bssid_set = 0;
  memset(conf.sta.bssid, 0, sizeof(conf.sta.bssid));
  conf.sta.channel = 0;
  conf.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
  conf.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
  return esp_wifi_set_config(WIFI_IF_STA, &conf) == ESP_OK;
}

void WiFiRoamHandler(bool JustConnected) {
  if (RoamBssidLocked && millis() - RoamLockMillis >= ROAM_CLEAR_LOCK_EVERY) {  // Connected after a roam or an unlock
    RoamLockMillis = millis();
    if (ClearSavedAPLock()) { RoamBssidLocked = false; }
  }
  if (JustConnected) {
    RoamLastCheck = millis() - ROAM_CHECK_INTERVAL + ROAM_FIRST_CHECK;
    RoamScanRunning = false;
  }
  if (!RoamScanRunning) {
    if (millis() - RoamLastCheck < ROAM_CHECK_INTERVAL) { return; }
    RoamLastCheck = millis();
    if (WiFi.RSSI() > ROAM_WEAK_RSSI) { return; }
    if (WiFi.scanNetworks(true, false) == WIFI_SCAN_FAILED) { return; }  // Asynchronous scan: the CN105 loop keeps running
    RoamScanRunning = true;
    return;
  }
  int16_t n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) { return; }
  RoamScanRunning = false;
  if (n <= 0) {
    WiFi.scanDelete();
    return;
  }
  String CurrentSSID = WiFi.SSID();
  int32_t CurrentRSSI = WiFi.RSSI();
  uint8_t CurrentBSSID[6];
  memcpy(CurrentBSSID, WiFi.BSSID(), 6);
  int Best = -1;
  int32_t BestRSSI = -127;
  for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i) == CurrentSSID && WiFi.RSSI(i) > BestRSSI) {
      Best = i;
      BestRSSI = WiFi.RSSI(i);
    }
  }
  if (Best >= 0 && BestRSSI >= CurrentRSSI + ROAM_MIN_GAIN && memcmp(WiFi.BSSID(Best), CurrentBSSID, 6) != 0) {
    uint8_t TargetBSSID[6];
    memcpy(TargetBSSID, WiFi.BSSID(Best), 6);
    int32_t TargetChannel = WiFi.channel(Best);
    RoamSSID = CurrentSSID;
    RoamPSK = WiFi.psk();
    WiFi.scanDelete();
    DEBUG_PRINT(F("WiFi roam: "));
    DEBUG_PRINT(CurrentRSSI);
    DEBUG_PRINT(F(" dBm -> "));
    DEBUG_PRINT(BestRSSI);
    DEBUG_PRINTLN(F(" dBm"));
    RoamCount++;
    RoamBssidLocked = true;  // Cleared by ClearSavedAPLock() once connected
    WiFi.begin(RoamSSID.c_str(), RoamPSK.c_str(), TargetChannel, TargetBSSID);
    RoamLockMillis = millis();
    return;
  }
  WiFi.scanDelete();
}

void WiFiRoamUnlock(unsigned long DisconnectedFor) {
  // Repeats every 30 s until connected (WiFiRoamHandler then clears RoamBssidLocked), in case an attempt does not start
  if (RoamBssidLocked && DisconnectedFor >= ROAM_UNLOCK_AFTER && millis() - RoamLockMillis >= ROAM_UNLOCK_AFTER) {
    DEBUG_PRINTLN(F("WiFi roam: AP lost, reconnecting without the AP lock"));
    WiFi.disconnect(false, false);
    RoamCount++;
    WiFi.begin(RoamSSID.c_str(), RoamPSK.c_str());
    RoamLockMillis = millis();
  }
}
#endif


#ifdef ARDUINO_WT32_ETH01
// WARNING: onEvent is called from a separate FreeRTOS task (thread)!
void onEvent(arduino_event_id_t event) {
  switch (event) {
    case ARDUINO_EVENT_ETH_START:
      //DEBUG_PRINTLN(F("ETH Started"));
      // The hostname must be set after the interface is started, but needs
      // to be set before DHCP, so set it from the event handler thread.
      ETH.setHostname("Ecodan-Bridge");
      break;
    case ARDUINO_EVENT_ETH_CONNECTED:
      DEBUG_PRINTLN(F("ETH Connected"));
      break;
    case ARDUINO_EVENT_ETH_GOT_IP:
      //DEBUG_PRINTLN(F("ETH Got IP"));
      //DEBUG_PRINTLN(ETH);
      eth_connected = true;
      break;
    case ARDUINO_EVENT_ETH_LOST_IP:
      //DEBUG_PRINTLN(F("ETH Lost IP"));
      eth_connected = false;
      break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:
      //DEBUG_PRINTLN(F("ETH Disconnected"));
      eth_connected = false;
      break;
    case ARDUINO_EVENT_ETH_STOP:
      //DEBUG_PRINTLN(F("ETH Stopped"));
      eth_connected = false;
      break;
    default: break;
  }
}
#endif