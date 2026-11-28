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
#include <FS.h>
#include <LittleFS.h>
#include <ESPmDNS.h>
#include <Preferences.h>

void writeFile(fs::FS& fs, const char* path, const char* message) {
  Serial.printf("Writing file: %s\r\n", path);
  File file = fs.open(path, "w");
  if (!file) {
    Serial.println("- failed to open file for writing");
    return;
  }
  if (file.print(message)) {
    Serial.println("- file written");
  } else {
    Serial.println("- write failed");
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

String message1 = "Booting...";
String message1Old = message1;

String message2 = "If you can read this, something has gone wrong. Please tell me, so I can fix it.";
String message2Old = message2;

int settingUp = 1;

int rotation = 2;

int sleepiness = 1;

String displaytext = message1;


String indexOrig = "An error has occured. Plese fix it.";


// You can customize the SSID name and change the password
String ssid = "Ultracooldood Lanyard Card";
String password = "12345678";
String mdnsName = "lanyard";

const char* input1 = "input1";
const char* input2 = "input2";
const char* PARAM_INPUT_C = "inputC";
const char* PARAM_INPUT_S = "inputS";
const char* apSSID = "apSSID";
const char* appwd = "apPassword";
// Create AsyncWebServer object on port 80
AsyncWebServer server(80);

Preferences lanyardPrefs;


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

void changeMessage() {
  int totalMessages = getTotalMessages();
  if (totalMessages == 0) {
    displaytext = "You broke something, and now there aren't any messages to display. You might want to get that checked out.";
  } else {
    int lastMessage = lanyardPrefs.getInt("lastMessage", 0);
    int nextMessage = (lastMessage + 1) % totalMessages;
    String nextMessageFile = "/message" + String(nextMessage + 1) + ".txt";
    displaytext = readFile(LittleFS, nextMessageFile.c_str());
    lanyardPrefs.putInt("lastMessage", nextMessage);
    helloWorld();
  }
}

void updateIndex() {
  indexOrig.replace("You haven't implemented the code for your other message to display correctly. Maybe fix it?", message2);
  indexOrig.replace("If the text box above works but this didn't, I'm slightly concerned.", message2Old);
  indexOrig.replace("It doesn't work. Try fixing it.", message1);
  indexOrig.replace("This should be displaying the previous message. If it isn't, it needs to be fixed", message1Old);
  indexOrig.replace("ULC", lanyardPrefs.getString("apssid"));
  indexOrig.replace("appwd", lanyardPrefs.getString("appwd"));  
  writeFile(LittleFS, "/index.html", indexOrig.c_str());
  indexOrig = readFile(LittleFS, "/indexOrig.html");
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

  indexOrig.replace("It doesn't work. Try fixing it.", readFile(LittleFS, "/message1.txt"));
  indexOrig.replace("This should be displaying the previous message. If it isn't, it needs to be fixed", readFile(LittleFS, "/message1Old.txt"));
  indexOrig.replace("You haven't implemented the code for your other message to display correctly. Maybe fix it?", readFile(LittleFS, "/message2.txt"));
  indexOrig.replace("If the text box above works but this didn't, I'm slightly concerned.", readFile(LittleFS, "/message2Old.txt"));
  indexOrig.replace("ULC", lanyardPrefs.getString("apssid"));
  indexOrig.replace("appwd", lanyardPrefs.getString("appwd"));
  writeFile(LittleFS, "/index.html", indexOrig.c_str());
  indexOrig = readFile(LittleFS, "/indexOrig.html");

  message2 = readFile(LittleFS, "/message2.txt");
  message2Old = message2;

  message1 = readFile(LittleFS, "/message1.txt");
  message1Old = message1;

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

  server.on("/get", HTTP_GET, [](AsyncWebServerRequest* request) {
    String inputParam;
    if (request->hasParam(input1)) {
      // GET input1 value on <ESP_IP>/get?input1=<message1>
      message1 = request->getParam(input1)->value();
      inputParam = input1;
      Serial.println(message1);
      request->redirect("/");

    }
    if (request->hasParam(input2)) {
      // GET input1 value on <ESP_IP>/get?input1=<message1>
      message2 = request->getParam(input2)->value();
      inputParam = input2;
      Serial.println(message2);
      request->redirect("/");
    }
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

  if (lanyardPrefs.getInt("lastMessage") == 0) {
    displaytext = readFile(LittleFS, "/message1.txt");
  } else if (lanyardPrefs.getInt("lastMessage") == 1) {
    displaytext = readFile(LittleFS, "/message2.txt");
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

    if (message2 != message2Old) {
      updateIndex();
      writeFile(LittleFS, "/message2.txt", message2.c_str());
      writeFile(LittleFS, "/message2Old.txt", message2Old.c_str());
      if (settingUp == 0) {
        displaytext = message2;
        message2Old = message2;
        lanyardPrefs.putInt("lastMessage", 1);
      }
      helloWorld();
    } else if (message1 != message1Old) {
      updateIndex();
      writeFile(LittleFS, "/message1.txt", message1.c_str());
      writeFile(LittleFS, "/message1Old.txt", message1Old.c_str());
      if (settingUp == 0) {
        displaytext = message1;
        message1Old = message1;
        lanyardPrefs.putInt("lastMessage", 0);
      }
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
