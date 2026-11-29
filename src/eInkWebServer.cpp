// GxEPD2_HelloWorld.ino by Jean-Marc Zingg
//
// Display Library example for SPI e-paper panels from Dalian Good Display and boards from Waveshare.
// Requires HW SPI and Adafruit_GFX. Caution: the e-paper panels require 3.3V supply AND data lines!
//
// Display Library based on Demo Example from Good Display: https://www.good-display.com/companyfile/32/
//
// Author: Jean-Marc Zingg
//
// Version: see library.properties
//
// Library: https://github.com/ZinggJM/GxEPD2

// Supporting Arduino Forum Topics (closed, read only):
// Good Display ePaper for Arduino: https://forum.arduino.cc/t/good-display-epaper-for-arduino/419657
// Waveshare e-paper displays with SPI: https://forum.arduino.cc/t/waveshare-e-paper-displays-with-spi/467865
//
// Add new topics in https://forum.arduino.cc/c/using-arduino/displays/23 for new questions and issues

// see GxEPD2_wiring_examples.h for wiring suggestions and examples
// if you use a different wiring, you need to adapt the constructor parameters!

// uncomment next line to use class GFX of library GFX_Root instead of Adafruit_GFX
//#include <GFX.h>

// #include "Brown12pt7b.h"
// #include "FreeMonoBold9pt7b.h"
#include <GxEPD2_BW.h>
#include <GxEPD2_3C.h>
#include <GxEPD2_4C.h>
#include <GxEPD2_7C.h>
#include "CONSOLA5pt7b.h"
#include <WiFi.h>
#include <ESPAsyncWebServer.h>
#include <AsyncTCP.h>
#include <cstring>
#include <FS.h>
#include <LittleFS.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <atomic>

bool writeFile(fs::FS& fs, const char* path, const char* message) {
  Serial.printf("Writing file: %s\r\n", path);
  File file = fs.open(path, "w");
  if (!file) {
    Serial.println("- failed to open file for writing");
    return false;
  }
  const size_t expectedLength = std::strlen(message);
  if (file.print(message) == expectedLength) {
    Serial.println("- file written");
    return true;
  } else {
    Serial.println("- write failed");
    return false;
  }
}

String readFile(fs::FS& fs, const char* path) {
  Serial.printf("Reading file: %s\r\n", path);
  File file = fs.open(path, "r");
  if (!file || file.isDirectory()) {
    Serial.println("- empty file or failed to open file");
    return String();
  }
  Serial.println("- read from file:");
  String fileContent;
  while (file.available()) {
    fileContent += String((char)file.read());
  }
  Serial.println(fileContent);
  return fileContent;
}

// Setup XIAO ESP32C3 With Waveshare 1.54 inch E-paper Display
#define MAX_DISPLAY_BUFFER_SIZE 800
#define MAX_HEIGHT(EPD) (EPD::HEIGHT <= MAX_DISPLAY_BUFFER_SIZE / (EPD::WIDTH / 8) ? EPD::HEIGHT : MAX_DISPLAY_BUFFER_SIZE / (EPD::WIDTH / 8))
#define GxEPD2_DISPLAY_CLASS GxEPD2_4C
#define GxEPD2_DRIVER_CLASS GxEPD2_150_BN  // DEPG0150BN 200x200, SSD1681, (FPC8101), TTGO T5 V2.4.1
//#define GxEPD2_DRIVER_CLASS GxEPD2_154_GDEY0154D67  // GDEY0154D67 200x200, SSD1681, (FPC-B001 20.05.21)
//GxEPD2_DISPLAY_CLASS<GxEPD2_DRIVER_CLASS, MAX_HEIGHT(GxEPD2_DRIVER_CLASS)> display(GxEPD2_DRIVER_CLASS(/*CS=*/ 10, /*DC=*/ 8, /*RST=*/ 9, /*BUSY=*/ 7)); // Duemilamove
//GxEPD2_DISPLAY_CLASS<GxEPD2_DRIVER_CLASS, MAX_HEIGHT(GxEPD2_DRIVER_CLASS)> display(GxEPD2_DRIVER_CLASS(/*CS=*/2, /*DC=*/3, /*RST=*/4, /*BUSY=*/5));  // XIAO ESP32C3
GxEPD2_4C<GxEPD2_154c_GDEM0154F51H, GxEPD2_154c_GDEM0154F51H::HEIGHT> display(GxEPD2_154c_GDEM0154F51H(/*CS=*/2, /*DC=*/3, /*RST=*/4, /*BUSY=*/5)); // 4-colour screen

#define switchPin 21

#define refreshPin 6

int settingUp = 1;

int rotation = 2;

int sleepiness = 1;

String displaytext;


String indexOrig = "An error has occured. Plese fix it.";


// You can customize the SSID name and change the password
String ssid = "Ultracooldood Lanyard Card";
String password = "12345678";
String mdnsName = "lanyard";

const char* PARAM_INPUT_C = "inputC";
const char* PARAM_INPUT_S = "inputS";
const char* apSSID = "apSSID";
const char* appwd = "apPassword";
// Create AsyncWebServer object on port 80
AsyncWebServer server(80);

Preferences lanyardPrefs;
std::atomic<bool> displayUpdatePending(false);


void helloWorld() {
  display.init(115200, true, 2, false);  // USE THIS for Waveshare boards with "clever" reset circuit, 2ms reset pulse - wake the board
  display.setRotation(rotation);
  display.setFont(&CONSOLA5pt7b);
  display.setTextColor(GxEPD_BLACK);
  int16_t tbx, tby;
  uint16_t tbw, tbh;
  display.getTextBounds(displaytext, 0, 0, &tbx, &tby, &tbw, &tbh);
  // center the bounding box by transposition of the origin:
  uint16_t x = 0;
  uint16_t y = ((display.height() - tbh) / 2) - tby;
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    display.setCursor(x, y);
    display.print(displaytext);
  } while (display.nextPage());
  display.hibernate(); 
}

int getTotalMessages() {
  int totalMessages = 0;
  while (true) {
    String checkMessage = "message" + String(totalMessages + 1);
    if (LittleFS.exists("/" + checkMessage + ".txt")) {
      totalMessages++;
    } else {
      break;
    }
  }
  return totalMessages;
}

String messageFilePath(uint32_t messageIndex, bool previous = false) {
  return "/message" + String(messageIndex) + (previous ? "Old" : "") + ".txt";
}

uint32_t getMaxMessages() {
  uint32_t storageLimit = LittleFS.totalBytes() / 1024;
  uint32_t existingMessages = getTotalMessages();
  return storageLimit > existingMessages ? storageLimit : existingMessages;
}

String jsonEscape(const String& value) {
  String escaped;
  for (size_t i = 0; i < value.length(); i++) {
    const unsigned char character = static_cast<unsigned char>(value[i]);
    switch (character) {
      case '"': escaped += "\\\""; break;
      case '\\': escaped += "\\\\"; break;
      case '\b': escaped += "\\b"; break;
      case '\f': escaped += "\\f"; break;
      case '\n': escaped += "\\n"; break;
      case '\r': escaped += "\\r"; break;
      case '\t': escaped += "\\t"; break;
      default:
        if (character < 0x20) {
          const char hex[] = "0123456789abcdef";
          escaped += "\\u00";
          escaped += hex[character >> 4];
          escaped += hex[character & 0x0f];
        } else {
          escaped += static_cast<char>(character);
        }
    }
  }
  return escaped;
}

void changeMessage() {
  int totalMessages = getTotalMessages();
  if (totalMessages == 0) {
    displaytext = "You broke something, and now there aren't any messages to display. You might want to get that checked out.";
  } else {
    int lastMessage = lanyardPrefs.getInt("lastMessage", 0);
    int nextMessage = (lastMessage + 1) % totalMessages;
    String nextMessageFile = messageFilePath(nextMessage + 1);
    displaytext = readFile(LittleFS, nextMessageFile.c_str());
    lanyardPrefs.putInt("lastMessage", nextMessage);
    helloWorld();
  }
}

void setup() {
  settingUp = 1;

  gpio_wakeup_enable(GPIO_NUM_6, GPIO_INTR_LOW_LEVEL);  // Sleep wakeup pins
  gpio_wakeup_enable(GPIO_NUM_21, GPIO_INTR_LOW_LEVEL);   
  esp_sleep_enable_gpio_wakeup();

  //display.init(115200); // default 10ms reset pulse, e.g. for bare panels with DESPI-C02
  //display.init(115200, true, 2, false);  // USE THIS for Waveshare boards with "clever" reset circuit, 2ms reset pulse
  /* //Displays Ultracooldood Logo on startup
  display.setRotation(4);
  display.setFont(&Brown12pt7b);
  display.setTextColor(GxEPD_BLACK);
  int16_t tbx, tby;
  uint16_t tbw, tbh;
  display.getTextBounds("@ultracooldood", 0, 0, &tbx, &tby, &tbw, &tbh);
  // center the bounding box by transposition of the origin:
  uint16_t x = ((display.width() - tbw) / 2) - tbx;
  uint16_t y = ((display.height() - tbh) / 2) - tby;
  display.setFullWindow();
  display.firstPage();
  do {
    display.fillScreen(GxEPD_WHITE);
    display.setCursor(x, y);
    display.print("@ultracooldood");
  } while (display.nextPage());
  delay(50);
  */

  pinMode(switchPin, INPUT_PULLUP);
  // Serial port for debugging purposes
  Serial.begin(115200);

  // Initialize LittleFS
  if (!LittleFS.begin()) {
    Serial.println("An Error has occurred while mounting LittleFS");
    return;
  }

  lanyardPrefs.begin("prefs", false);

  bool doesExist = lanyardPrefs.isKey("apssid");

  if (doesExist == false) {
    lanyardPrefs.putString("apssid", ssid);
    lanyardPrefs.putString("appwd", password);
  }

  ssid = lanyardPrefs.getString("apssid", "Ultracooldood Lanyard Card");
  password = lanyardPrefs.getString("appwd", "12345678");

  indexOrig = readFile(LittleFS, "/indexOrig.html");
  indexOrig.replace("ULC", lanyardPrefs.getString("apssid"));
  indexOrig.replace("appwd", lanyardPrefs.getString("appwd"));
  writeFile(LittleFS, "/index.html", indexOrig.c_str());
  indexOrig = readFile(LittleFS, "/indexOrig.html");

  // Start Wi-Fi
  WiFi.softAP(ssid, password);

  if (!MDNS.begin(mdnsName)) {
    Serial.println("Error setting up MDNS responder!");
    while(1) {
      delay(1000);
    }
  }

  MDNS.addService("_http", "_tcp", 80);
  Serial.println("mDNS responder started. Access your ESP32 at http://" + String(mdnsName) + ".local");

  // Print ESP32 Local IP Address
  Serial.println(WiFi.softAPIP());

  // Route for root / web page
  server.on("/", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/index.html", "text/html");
  });

  // Route to load style.css file
  server.on("/style.css", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/style.css", "text/css");
  });

  server.on("/textBoxIcon.png", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/textBoxIcon.png", "image/png");
  });

  server.on("/moonStars.png", HTTP_GET, [](AsyncWebServerRequest* request) {
    request->send(LittleFS, "/moonStars.png", "image/png");
  });

  server.on("/messages", HTTP_GET, [](AsyncWebServerRequest* request) {
    const int totalMessages = getTotalMessages();
    String response = "{\"maxMessages\":" + String(getMaxMessages()) + ",\"messages\":[";
    for (int messageIndex = 1; messageIndex <= totalMessages; messageIndex++) {
      if (messageIndex > 1) {
        response += ",";
      }
      String currentPath = messageFilePath(messageIndex);
      String previousPath = messageFilePath(messageIndex, true);
      response += "{\"index\":" + String(messageIndex);
      response += ",\"text\":\"" + jsonEscape(readFile(LittleFS, currentPath.c_str())) + "\"";
      response += ",\"previous\":\"" + jsonEscape(readFile(LittleFS, previousPath.c_str())) + "\"}";
    }
    response += "]}";
    request->send(200, "application/json", response);
  });

  server.on("/message", HTTP_POST, [](AsyncWebServerRequest* request) {
    uint32_t messageIndex = 0;
    String messageText;
    bool foundMessage = false;

    for (size_t parameterIndex = 0; parameterIndex < request->params(); parameterIndex++) {
      const AsyncWebParameter* parameter = request->getParam(parameterIndex);
      String parameterName = parameter->name();
      if (!parameterName.startsWith("input")) {
        continue;
      }

      if (foundMessage || parameterName.length() == 5) {
        request->send(400, "text/plain", "Submit exactly one inputN field.");
        return;
      }

      uint32_t parsedIndex = 0;
      for (size_t characterIndex = 5; characterIndex < parameterName.length(); characterIndex++) {
        const char character = parameterName[characterIndex];
        if (character < '0' || character > '9') {
          request->send(400, "text/plain", "Message field name must be input followed by a number.");
          return;
        }
        const uint32_t digit = character - '0';
        if (parsedIndex > (0xFFFFFFFFUL - digit) / 10) {
          request->send(400, "text/plain", "Message number is too large.");
          return;
        }
        parsedIndex = parsedIndex * 10 + digit;
      }

      messageIndex = parsedIndex;
      messageText = parameter->value();
      foundMessage = true;
    }

    if (!foundMessage || messageIndex == 0 || messageIndex > getMaxMessages()) {
      request->send(400, "text/plain", "Message number is invalid or exceeds available storage.");
      return;
    }

    const uint32_t existingMessages = getTotalMessages();
    for (uint32_t index = existingMessages + 1; index <= messageIndex; index++) {
      String path = messageFilePath(index);
      if (!LittleFS.exists(path.c_str()) && !writeFile(LittleFS, path.c_str(), "")) {
        request->send(500, "text/plain", "Could not create the message file; storage may be full.");
        return;
      }
    }

    String currentPath = messageFilePath(messageIndex);
    String previousPath = messageFilePath(messageIndex, true);
    String currentText = readFile(LittleFS, currentPath.c_str());
    if (messageText != currentText) {
      if (!writeFile(LittleFS, previousPath.c_str(), currentText.c_str()) ||
          !writeFile(LittleFS, currentPath.c_str(), messageText.c_str())) {
        request->send(500, "text/plain", "Could not save the message; storage may be full.");
        return;
      }

      if (messageIndex == static_cast<uint32_t>(lanyardPrefs.getInt("lastMessage", 0) + 1)) {
        displayUpdatePending.store(true);
      }
    }

    request->redirect("/");
  });

  server.on("/get", HTTP_GET, [](AsyncWebServerRequest* request) {
    if (request->hasParam(PARAM_INPUT_C)) {
      changeMessage();
      request->redirect("/");
    }
    if (request->hasParam(PARAM_INPUT_S)) {
      /*rotation += 1;
      if (rotation > 4) {
        rotation = 1;
        
      }
      */
      request->redirect("/");
      //sleepiness = 1;
      esp_light_sleep_start();
    }
    if (request->hasParam(apSSID)) {
      request->redirect("/");
      ssid = apSSID;
      lanyardPrefs.putString("apssid", ssid);
    }
    if (request->hasParam(appwd)) {
      request->redirect("/");
      password = appwd;
      lanyardPrefs.putString("appwd", password);
    }
  });



  // Start server
  server.begin();

  const int totalMessages = getTotalMessages();
  if (totalMessages > 0) {
    int currentMessage = lanyardPrefs.getInt("lastMessage", 0) + 1;
    if (currentMessage < 1 || currentMessage > totalMessages) {
      currentMessage = 1;
      lanyardPrefs.putInt("lastMessage", 0);
    }
    String currentPath = messageFilePath(currentMessage);
    displaytext = readFile(LittleFS, currentPath.c_str());
  }

  //helloWorld();

  //if (sleepiness == 1) {
 //   esp_light_sleep_start();
 // }

  settingUp = 0;
}

void loop() {

  if (settingUp == 0) {
    delay(10);

    if (displayUpdatePending.exchange(false)) {
      const int currentMessage = lanyardPrefs.getInt("lastMessage", 0) + 1;
      String currentPath = messageFilePath(currentMessage);
      displaytext = readFile(LittleFS, currentPath.c_str());
      helloWorld();
    }

    if (digitalRead(switchPin) == LOW) {
      changeMessage();
    }
    
    if (digitalRead(refreshPin) == LOW) {

      helloWorld();
    }
  }
}
