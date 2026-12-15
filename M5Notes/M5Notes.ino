#include <M5Unified.h>
#include <WiFi.h>
#include <WebServer.h>
#include <LittleFS.h>
#include <Update.h>

const char* AP_SSID = "M5Notes";
const char* AP_PASS = "12345678";
const char* FILE_PATH = "/note.txt";
const int CHARS_PER_PAGE = 90;
const char* FW_VERSION = "1.2";

WebServer server(80);
String pageText;
int pageIndex = 0;
int pageCount = 1;

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>M5 Notes</title>
<style>
body{font-family:sans-serif;padding:16px;max-width:600px;margin:auto}
textarea{width:100%;height:50vh;font-size:16px}
button{font-size:18px;padding:10px 20px;margin-top:8px}
</style></head><body>
<h3>Текст для M5StickS3</h3>
<form method="POST" action="/save">
<textarea name="text" placeholder="Вставте текст тут..."></textarea><br>
<button type="submit">Зберегти</button>
</form>
<p><a href="/update">Оновити прошивку</a></p>
</body></html>
)rawliteral";

const char UPDATE_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Оновлення</title>
<style>
body{font-family:sans-serif;padding:16px;max-width:600px;margin:auto}
button{font-size:18px;padding:10px 20px;margin-top:8px}
</style></head><body>
<h3>Оновлення прошивки</h3>
<p>Версія зараз: FW_VER_PLACEHOLDER</p>
<form method="POST" action="/update" enctype="multipart/form-data">
<input type="file" name="firmware" accept=".bin"><br>
<button type="submit">Прошити</button>
</form>
<p>Після оновлення стік перезавантажиться.</p>
<p><a href="/">Назад</a></p>
</body></html>
)rawliteral";

void handleRoot() {
  server.send(200, "text/html; charset=utf-8", INDEX_HTML);
}

void handleUpdatePage() {
  String html = UPDATE_HTML;
  html.replace("FW_VER_PLACEHOLDER", FW_VERSION);
  server.send(200, "text/html; charset=utf-8", html);
}

void handleUpdateDone() {
  if (Update.hasError()) {
    server.send(500, "text/plain; charset=utf-8", "Помилка прошивки");
  } else {
    server.send(200, "text/plain; charset=utf-8", "Готово. Стік перезавантажується...");
    delay(500);
    ESP.restart();
  }
}

void handleUpdateUpload() {
  HTTPUpload& up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    Update.begin(UPDATE_SIZE_UNKNOWN);
  } else if (up.status == UPLOAD_FILE_WRITE) {
    Update.write(up.buf, up.currentSize);
  } else if (up.status == UPLOAD_FILE_END) {
    Update.end(true);
  }
}

void loadFile() {
  pageText = "";
  File f = LittleFS.open(FILE_PATH, "r");
  if (f) {
    pageText = f.readString();
    f.close();
  }
  pageCount = (pageText.length() + CHARS_PER_PAGE - 1) / CHARS_PER_PAGE;
  if (pageCount < 1) pageCount = 1;
}

String getPage(int idx) {
  int start = idx * CHARS_PER_PAGE;
  if (start >= (int)pageText.length()) return "";
  return pageText.substring(start, start + CHARS_PER_PAGE);
}

void showPage() {
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextColor(TFT_WHITE, TFT_BLACK);
  M5.Display.setTextSize(1);
  M5.Display.setCursor(4, 4);
  M5.Display.setTextWrap(true);
  if (pageText.length() == 0) {
    M5.Display.println("Файл порожній.");
    M5.Display.println("Відкрийте 192.168.4.1");
  } else {
    M5.Display.print(getPage(pageIndex));
  }
  M5.Display.setCursor(4, M5.Display.height() - 12);
  M5.Display.printf("%d / %d", pageIndex + 1, pageCount);
}

void handleSave() {
  if (!server.hasArg("text") || server.arg("text").length() == 0) {
    server.send(400, "text/plain; charset=utf-8", "Порожній текст");
    return;
  }
  File f = LittleFS.open(FILE_PATH, "w");
  if (!f) {
    server.send(500, "text/plain; charset=utf-8", "Помилка запису");
    return;
  }
  f.print(server.arg("text"));
  f.close();
  loadFile();
  pageIndex = 0;
  showPage();
  server.send(200, "text/html; charset=utf-8",
    "<meta charset='utf-8'><p>Збережено. <a href='/'>Назад</a></p>");
}

void setup() {
  auto cfg = M5.config();
  M5.begin(cfg);
  M5.Display.setRotation(1);
  M5.Display.setFont(&lgfx::fonts::lgfxJapanGothic);

  if (!LittleFS.begin(true)) {
    M5.Display.println("LittleFS error");
    while (true) delay(1000);
  }

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.on("/update", HTTP_GET, handleUpdatePage);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
  server.begin();

  loadFile();
  showPage();
}

void loop() {
  M5.update();
  server.handleClient();

  if (M5.BtnA.wasPressed()) {
    if (pageIndex < pageCount - 1) pageIndex++;
    showPage();
  }
  if (M5.BtnA.pressedFor(1000)) {
    pageIndex = 0;
    showPage();
  }
  if (M5.BtnB.wasPressed()) {
    if (pageIndex > 0) pageIndex--;
    showPage();
  }
}
