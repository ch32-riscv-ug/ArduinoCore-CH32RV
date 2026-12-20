// en: A small web server: a page, a query argument, a path argument, a POST body and a 404 page.
// ja: 小さなWebサーバー。ページ、クエリの引数、パスの引数、POSTの本文、404のページ。
// en: Wiring and operation: README.md.
// ja: 配線と操作: README.ja.md。

/* requires: ETHERNET */

#include <Network.h>
#include <WebServer.h>

WebServer server(80);

static void handleRoot()
{
    String page = "<!DOCTYPE html><html><body><h1>CH32RV</h1><p>Up ";
    page += millis() / 1000;
    page += " s</p><p><a href=\"/hello?name=you\">/hello?name=you</a> / "
            "<a href=\"/square/12\">/square/12</a></p></body></html>";
    server.send(200, "text/html", page);
}

static void handleHello()
{
    // en: arg() reads the query (?name=...) and a form-encoded POST body alike.
    // ja: arg()はクエリ（?name=...）とフォームのPOSTの本文を同じように読む。
    const String name = server.hasArg("name") ? server.arg("name") : String("world");
    server.send(200, "text/plain", "Hello, " + name + "!\n");
}

static void handleSquare()
{
    // en: pathArg(0) is the {} of the UriBraces below.
    // ja: pathArg(0)は下のUriBracesの{}の部分。
    const long n = server.pathArg(0).toInt();
    server.send(200, "text/plain", String(n) + " squared is " + String(n * n) + "\n");
}

static void handleEcho()
{
    // en: arg("plain") is the body as it came (up to WEBSERVER_MAX_BODY_BYTES).
    // ja: arg("plain")は届いたままの本文（WEBSERVER_MAX_BODY_BYTESまで）。
    server.send(200, "text/plain", server.arg("plain"));
}

static void handleNotFound()
{
    server.send(404, "text/plain", "Not found: " + server.uri() + "\n");
}

void setup()
{
    Serial.begin(115200);
    delay(100);
    if (!ETH.begin()) {
        Serial.println("ETH.begin() failed");
        return;
    }
    while (!ETH.hasIP()) {
        delay(100);
    }
    server.on("/", handleRoot);
    server.on("/hello", handleHello);
    server.on(UriBraces("/square/{}"), HTTP_GET, handleSquare);
    server.on("/echo", HTTP_POST, handleEcho);
    server.onNotFound(handleNotFound);
    server.begin();
    Serial.print("Open http://");
    Serial.print(ETH.localIP());
    Serial.println("/");
}

void loop()
{
    server.handleClient();
}
