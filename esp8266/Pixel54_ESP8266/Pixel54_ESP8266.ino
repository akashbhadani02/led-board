#include <ESP8266WiFi.h>
#include <WiFiUdp.h>
#include <Adafruit_NeoPixel.h>
#include <EEPROM.h>
#include <string.h>

const char* WIFI_SSID = "AB";
const char* WIFI_PASSWORD = "hiyan41725";
#define LED_PIN D4
#define LED_COUNT 54
#define COLS 6
#define UDP_PORT 4210
#define DISCOVERY_PORT 4211
#define EEPROM_SIZE 512
#define FRAME_MAGIC 0x54A6
#define TICKER_MAGIC 0x54C3

Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);
WiFiUDP udp;
uint8_t brightness=166, packet[256], currentFrame[LED_COUNT*3];
uint32_t lastSave=0, tickerTick=0;
bool frameDirty=false, udpStarted=false, tickerActive=false;
uint32_t lastHello=0;
IPAddress broadcastIP;
const char* FONT_CHARS="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-.:/ ";
const uint8_t FONT[41][5]={
{14,17,17,31,17},{30,17,30,17,30},{14,17,16,17,14},{30,17,17,17,30},{31,16,30,16,31},{31,16,30,16,16},{14,16,23,17,14},{17,17,31,17,17},{31,4,4,4,31},{7,2,2,18,12},{17,18,28,18,17},{16,16,16,16,31},{17,27,21,17,17},{17,25,21,19,17},{14,17,17,17,14},{30,17,30,16,16},{14,17,17,19,15},{30,17,30,18,17},{15,16,14,1,30},{31,4,4,4,4},{17,17,17,17,14},{17,17,17,10,4},{17,17,21,27,17},{17,10,4,10,17},{17,10,4,4,4},{31,2,4,8,31},
{14,17,19,21,14},{4,12,4,4,14},{14,17,2,4,31},{30,1,6,1,30},{2,6,10,31,2},{31,16,30,1,30},{14,16,30,17,14},{31,1,2,4,4},{14,17,14,17,14},{14,17,15,1,14},
{0,0,31,0,0},{0,0,0,0,4},{0,4,0,4,0},{1,2,4,8,16},{0,0,0,0,0}
};
struct TickerSettings{
 uint16_t magic; uint8_t enabled,speed,direction,orientation,rgb[3],map[LED_COUNT]; char text[60];
} ticker;
uint16_t tickerOffset=0;
int fontIndex(char c){const char*p=strchr(FONT_CHARS,c);return p?(int)(p-FONT_CHARS):40;}
uint16_t textColumns(){return strlen(ticker.text)*5;}
void applyFrame(){strip.setBrightness(brightness);for(int i=0;i<LED_COUNT;i++)strip.setPixelColor(i,strip.Color(currentFrame[i*3],currentFrame[i*3+1],currentFrame[i*3+2]));strip.show();}
void saveFrame(){EEPROM.put(0,FRAME_MAGIC);EEPROM.write(2,brightness);for(int i=0;i<sizeof(currentFrame);i++)EEPROM.write(3+i,currentFrame[i]);EEPROM.commit();frameDirty=false;lastSave=millis();}
void loadFrame(){uint16_t m=0;EEPROM.get(0,m);if(m!=FRAME_MAGIC){memset(currentFrame,0,sizeof(currentFrame));return;}brightness=EEPROM.read(2);for(int i=0;i<sizeof(currentFrame);i++)currentFrame[i]=EEPROM.read(3+i);}
void saveTicker(){EEPROM.put(200,ticker);EEPROM.commit();}
void loadTicker(){EEPROM.get(200,ticker);if(ticker.magic!=TICKER_MAGIC){memset(&ticker,0,sizeof(ticker));ticker.magic=TICKER_MAGIC;ticker.speed=5;ticker.orientation=0;ticker.rgb[1]=234;ticker.rgb[2]=255;for(int i=0;i<LED_COUNT;i++)ticker.map[i]=i;}}
// Compact 4x5 glyphs: merge the two middle source columns to reduce text width.
bool glyphPixel(uint16_t col,uint8_t glyphRow){
  if(glyphRow>=5||col>=textColumns())return false;
  uint16_t charCol=col%5;
  if(charCol>=4)return false; // one-column gap after each character
  int fi=fontIndex(ticker.text[col/5]);
  const uint8_t compactMasks[4]={16,8,6,1};
  return (FONT[fi][glyphRow]&compactMasks[charCol])!=0;
}
void tickerFrame() {
  const uint8_t w = ticker.orientation ? 9 : 6;
  const uint8_t h = ticker.orientation ? 6 : 9;
  const uint16_t cols = textColumns();
  const int start = ticker.direction == 0
      ? -(int)w + (int)tickerOffset
      : (int)cols - (int)tickerOffset;

  memset(currentFrame, 0, sizeof(currentFrame));
  for (uint8_t y = 0; y < h; y++) {
    for (uint8_t x = 0; x < w; x++) {
      const int c = start + x;
      const uint8_t glyphRow = ticker.orientation ? y : (y >= 2 ? y - 2 : 255);
      if (c >= 0 && c < cols && glyphRow < 5 && glyphPixel(c, glyphRow)) {
        const uint8_t cell = y * w + x;
        const uint8_t led = ticker.map[cell];
        if (led < LED_COUNT) {
          currentFrame[led * 3] = ticker.rgb[0];
          currentFrame[led * 3 + 1] = ticker.rgb[1];
          currentFrame[led * 3 + 2] = ticker.rgb[2];
        }
      }
    }
  }
  applyFrame();
  frameDirty = true;
  tickerOffset++;
  if (tickerOffset > cols + w) tickerOffset = 0;
}
void handleTicker(uint8_t*p,int n){if(n<64||memcmp(p,"TXT2",4)!=0)return;uint8_t len=p[63];if(len>59||n<64+len)return;ticker.enabled=1;ticker.speed=constrain(p[4],1,10);ticker.direction=p[5]&1;ticker.orientation=(p[5]>>1)&1;for(int i=0;i<3;i++)ticker.rgb[i]=p[6+i];for(int i=0;i<LED_COUNT;i++)ticker.map[i]=p[9+i];memset(ticker.text,0,sizeof(ticker.text));memcpy(ticker.text,p+64,len);ticker.magic=TICKER_MAGIC;tickerOffset=0;tickerTick=0;saveTicker();}
void setup(){
 Serial.begin(115200); EEPROM.begin(EEPROM_SIZE); strip.begin(); strip.clear();
 loadFrame(); loadTicker(); applyFrame();
 WiFi.mode(WIFI_STA); WiFi.setAutoReconnect(true); WiFi.begin(WIFI_SSID,WIFI_PASSWORD);
 Serial.println("Pixel54 starting Wi-Fi; 54 LEDs, 6x9.");
}
void loop(){
 if(WiFi.status()==WL_CONNECTED&&!udpStarted){
   udp.begin(UDP_PORT); udpStarted=true;
   IPAddress local=WiFi.localIP(), mask=WiFi.subnetMask();
   for(int i=0;i<4;i++) broadcastIP[i]=(local[i]&mask[i])|(~mask[i]);
   Serial.print("ESP IP: "); Serial.println(WiFi.localIP());
 }
 if(WiFi.status()!=WL_CONNECTED&&udpStarted){udp.stop();udpStarted=false;}
 if(udpStarted&&millis()-lastHello>=2000){
   lastHello=millis(); udp.beginPacket(broadcastIP,DISCOVERY_PORT); udp.write((const uint8_t*)"HELLO54",7); udp.endPacket();
 }
 if(udpStarted){int n=udp.parsePacket();if(n>0){n=udp.read(packet,sizeof(packet));
  if(n>=64&&!memcmp(packet,"TXT2",4))handleTicker(packet,n);
  else if(n==4&&!memcmp(packet,"TXT0",4)){ticker.enabled=0;saveTicker();saveFrame();}
  else if(n==5&&!memcmp(packet,"PXL!",4)){brightness=packet[4];strip.setBrightness(brightness);strip.show();frameDirty=true;}
  else if(n==4&&!memcmp(packet,"SAVE",4))saveFrame();
  else if(n==166&&!memcmp(packet,"PX54",4)&&!ticker.enabled){memcpy(currentFrame,packet+4,sizeof(currentFrame));applyFrame();frameDirty=true;}
 }}
 if(ticker.enabled&&millis()-tickerTick>= (uint32_t)max(50,450-(ticker.speed*38))){tickerTick=millis();tickerFrame();}
 if(frameDirty&&millis()-lastSave>120000UL)saveFrame();
}
