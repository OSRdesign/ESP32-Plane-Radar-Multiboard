#pragma once
#include <Arduino.h>
#include <WiFiClient.h>

// Plain HTTP/1.0 GET; no TLS, redirects or chunked encoding.
namespace http {

// Connects to host[:port] (names ending in .local use mDNS), sends the request and skips the
// headers. Returns the status code, or 0 when there was no answer. The body follows in client.
int get(WiFiClient& client, const String& hostPort, const String& path, uint32_t timeoutMs);

}  // namespace http
