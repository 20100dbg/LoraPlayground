#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>

#include <Arduino.h>
#include <RadioLib.h>
#include <ByteArrayList.h>

#define LORA_SCK 7    // confirmed
#define LORA_MISO 8   // confirmed
#define LORA_MOSI 9  // confirmed
#define LORA_DIO2 38
#define LORA_DIO1 39     // irq
#define LORA_BUSY 40
#define LORA_CS 41    //NSS
#define LORA_RESET 42

//https://github.com/ESP32Async/ESPAsyncWebServer/wiki#get-post-and-file-parameters

SX1262 radio = new Module(LORA_CS, LORA_DIO1, LORA_RESET, LORA_BUSY);

ByteArrayList messages;

volatile bool receivedFlag = false;
void setFlag(void) { receivedFlag = true; }

float freq = 868.0; //150-960mhz
float bw = 125.0; //125,250,500
uint8_t sf = 7; //7,8,9,10,11,12
uint8_t cr = 5; //5,6,7,8
uint16_t preambleLength = 8;
uint8_t syncWord = RADIOLIB_SX126X_SYNC_WORD_PRIVATE;
int8_t power = 10; //22, 17, 14, 10

const char* ssid = "LoRaPlayground";
const char* password = "";

IPAddress local_ip(192,168,0,1);
IPAddress gateway(192,168,0,1);
IPAddress subnet(255,255,255,0);

//WiFiServer server(80);
AsyncWebServer server(80);

int is_valid_hex(char x) {
  return !(x < 48 || (x > 57 && x < 65) || (x > 70 && x < 97) || x > 102);
}

void hexstr_to_bytes(char* hexstr, int count, byte* bytes) {

  for (int i = 0, j = 0; i < count; i++, j += 2) {
    if (!is_valid_hex(hexstr[j]) || !is_valid_hex(hexstr[j+1])) return;
    bytes[i] = (hexstr[j] % 32 + 9) % 25 * 16 + (hexstr[j+1] % 32 + 9) % 25;
  }
}

void bytes_to_hexstr(byte* bytes, int count, char* hexstr) {

  for (int i = 0; i < count; i++) {
    sprintf(&hexstr[i*2], "%02x", bytes[i]);
  }
}

void send_lora(byte* buffer, int count) {
    radio.clearDio1Action();
    radio.transmit(buffer, count);
    delay(20);
    radio.setDio1Action(setFlag);
    radio.startReceive();
}

void setup() {
  Serial.begin(115200);

  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(local_ip, gateway, subnet);
  WiFi.softAP(ssid, password);

  radio.begin(freq, bw, sf, cr, syncWord, power, preambleLength);
  radio.setFrequency(freq);
  
  radio.setDio1Action(setFlag);
  radio.startReceive();

  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(200, "text/html", "<h1>Welcome to LoRa Playground !</h1>"
                                    "Check <a href='/help'>/help</a> to see available commands<br><br>"
                                    "<a href='/config'>Show LoRa config</a><br><br>"
                                    "<a href='/send'>Send LoRa packet</a><br><br>"
                                    "<a href='/inbox'>Check inbox</a><br>"
                                    );
  });

  server.on("/help", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(200, "text/html", "<h1>Available endpoints</h1>"
                                     "POST /send Send a LoRa packet, 100 bytes max.<br>"
                                     "- Use <b>ascii</b> parameter to send simple text<br>"
                                     "- Use <b>bytes</b> parameter to send hex string that will be send as raw bytes (ex: 1A2300DEFF)<br>"
                                     "GET /send Form to send LoRa packet from your browser<br>"
                                     "GET /inbox Show last messages received (max 10)<br>"
                                     );
  });

  server.on("/config", HTTP_GET, [](AsyncWebServerRequest *request){

    /*
    String response = "<h1>LoRa config</h1>";
    response += "Frequency : " + freq + "<br>"
                "Bandwith : " + bw + "<br>"
                "Spreading factor : " + sf + "<br>"
                "Coding rate : " + cr + "<br>"
                "Preamble length : " + preambleLength + "<br>"
                "Sync word : " + syncWord + "<br>";
    */

    char *response = (char*)malloc(sizeof(char) * 200);
    int new_freq = freq * 1000;
    int new_bw = bw * 10;
    sprintf(response,"<h1>LoRa config</h1>"
                    "Frequency : %d.%d<br>"
                    "Bandwith : %d<br>"
                    "Spreading factor : %d<br>"
                    "Coding rate : %d<br>"
                    "Preamble length : %d<br>"
                    "Sync word : %d<br>",
                    new_freq/1000, new_freq%1000, new_bw/10, sf, cr, preambleLength, syncWord);


    request->send(200, "text/html", response);
  });

  server.on("/send", HTTP_GET, [](AsyncWebServerRequest *request){
    request->send(200, "text/html", "<form method='POST' action='/send'>"
                                    "ASCII : <input type='text' name='ascii' placeholder='Some text !'>"
                                    "<input type='submit'></form>"
                                    "<br><br>"
                                    "<form method='POST' action='/send'>"
                                    "BYTES : <input type='text' name='bytes' placeholder='1A23B4'>"
                                    "<input type='submit'></form>"
                                    );
  });

  server.on("/send", HTTP_POST, [](AsyncWebServerRequest *request){
    
    int params = request->params();
    int data_size = request->contentLength() - 6;
    
    if(request->hasParam("ascii", true)) {
      const AsyncWebParameter* p = request->getParam("ascii", true);

      byte msg[data_size];
      memcpy(msg, p->value().c_str(), data_size);
      
      send_lora(msg, data_size);
      request->send(200, "text/html", "");
    }
    else if(request->hasParam("bytes", true)) {
      const AsyncWebParameter* p = request->getParam("bytes", true);

      char hexstr[data_size];
      memcpy(hexstr, p->value().c_str(), data_size);

      int count = data_size / 2;
      byte bytes[count];
      hexstr_to_bytes(hexstr, data_size, bytes);

      send_lora(bytes, count);
      request->send(200, "text/html", "");
    }
    else {
      request->send(400, "text/html", "Something is wrong, check the <a href='/help'>/help</a> page");
    }
    
  });

  server.on("/inbox", HTTP_GET, [](AsyncWebServerRequest *request){

    String response = "";
    int nb = messages.count();
    
    if (nb > 0) {

      for (int i = 0; i < nb; i++) {
        struct ByteArray msg = messages.get_item(i);

        char txt[msg.length+1]{};
        memcpy(txt, msg.data, msg.length);
        txt[msg.length] = '\0';

        Serial.println(txt);
        response += txt;
        response += " - ";

        char hexstr[msg.length*2]{};
        bytes_to_hexstr(msg.data, msg.length, hexstr);
          
        Serial.println(hexstr);
        response += hexstr;
        response += "<br>";
      }      

      request->send(200, "text/html", response);
    }
    else {
      request->send(200, "text/html", "No message yet");
    }
  });

 
  server.begin();
}

void loop()
{
  if(receivedFlag) {
    receivedFlag = false;
    int count = radio.getPacketLength(true);
    
    if (count > 0) {
      byte received_buffer[count];
      int state = radio.readData(received_buffer, count);
      
      if (state == RADIOLIB_ERR_NONE) {
        int max_size = 100;
        if (count > max_size) {
          count = max_size;
        }

        Serial.print("nb received : ");
        Serial.println(count);

        for (int i = 0; i < count; i++) {
          Serial.print(received_buffer[i], HEX);
          Serial.print(" ");
        }
        
        messages.add(received_buffer, count);
      }
    }
  }
  delay(1);
}
