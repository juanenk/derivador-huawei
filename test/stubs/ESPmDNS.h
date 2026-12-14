#pragma once
struct MDNSStub { bool begin(const char*) { return true; } bool addService(const char*, const char*, unsigned short) { return true; } };
inline MDNSStub MDNS;
