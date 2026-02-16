#include <WiFi.h>
#include <WebServer.h>
#include <SPIFFS.h>
#include <ArduinoJson.h>
#include <vector>

// Helper functions for file operations
void saveCustomersToFile();
void loadCustomersFromFile();
void saveMilkRecordsToFile();
void loadMilkRecordsFromFile();

// Data structures
struct Customer {
  String id;
  String name;
  String address;
  String phone;
};

// In-memory customer database
std::vector<Customer> customers;

struct MilkRecord {
  String customerId;
  float amount;
  String timestamp;
};

std::vector<MilkRecord> milkRecords;

// Access Point (AP) credentials
const char* ssid = "SutToplamaCihazi";
const char* password = "sut-toplama-cihazi-123";

WebServer server(80);

void handleRoot() {
  File file = SPIFFS.open("/index.html", "r");
  if (!file) {
    server.send(500, "text/plain", "Dosya acilamadi");
    return;
  }
  server.streamFile(file, "text/html");
  file.close();
}

void handleApiStatus() {
  StaticJsonDocument<200> doc;

  // Örnek veriler (gerçek sensörler eklendiğinde güncellenecek)
  doc["temperature"] = random(20, 40);
  doc["ram_usage"] = random(30, 70);
  doc["sd_card_usage"] = random(10, 90);

  String output;
  serializeJson(doc, output);

  server.send(200, "application/json", output);
}

void handleGetCustomers() {
  DynamicJsonDocument doc(1024);
  JsonArray array = doc.to<JsonArray>();
  for (const auto& customer : customers) {
    JsonObject obj = array.createNestedObject();
    obj["id"] = customer.id;
    obj["name"] = customer.name;
    obj["address"] = customer.address;
    obj["phone"] = customer.phone;
  }
  String output;
  serializeJson(doc, output);
  server.send(200, "application/json", output);
}

void handleAddCustomer() {
  if (server.hasArg("plain") == false) {
    server.send(400, "text/plain", "Body not found");
    return;
  }

  StaticJsonDocument<256> doc;
  DeserializationError error = deserializeJson(doc, server.arg("plain"));

  if (error) {
    server.send(400, "text/plain", "JSON parse error");
    return;
  }

  String name = doc["name"];
  String address = doc["address"];
  String phone = doc["phone"];

  // Create a unique ID for the new customer
  String id = String(millis());

  customers.push_back({id, name, address, phone});
  saveCustomersToFile(); // Save changes to file

  server.send(200, "application/json", "{\"status\":\"success\"}");
}

void handleDeleteCustomer() {
  if (!server.hasArg("id")) {
    server.send(400, "text/plain", "ID not found");
    return;
  }
  String id = server.arg("id");

  auto it = std::remove_if(customers.begin(), customers.end(), [&](const Customer& c) {
    return c.id == id;
  });

  if (it != customers.end()) {
    customers.erase(it, customers.end());
    saveCustomersToFile();
    server.send(200, "application/json", "{\"status\":\"success\"}");
  } else {
    server.send(404, "text/plain", "Customer not found");
  }
}

void handleAddMilkRecord() {
  if (server.hasArg("plain") == false) {
    server.send(400, "text/plain", "Body not found");
    return;
  }

  StaticJsonDocument<128> doc;
  DeserializationError error = deserializeJson(doc, server.arg("plain"));

  if (error) {
    server.send(400, "text/plain", "JSON parse error");
    return;
  }

  String customerId = doc["customerId"];
  float amount = doc["amount"];
  String timestamp = String(millis()); // Simple timestamp for now

  milkRecords.push_back({customerId, amount, timestamp});
  saveMilkRecordsToFile();

  server.send(200, "application/json", "{\"status\":\"success\"}");
}

void handleNotFound(){
  server.send(404, "text/plain", "404: Not Found");
}

void setup() {
  Serial.begin(115200);

  // Initialize SPIFFS
  if(!SPIFFS.begin(true)){
    Serial.println("An Error has occurred while mounting SPIFFS");
    return;
  }

  // Start ESP32 in AP mode
  WiFi.softAP(ssid, password);
  IPAddress myIP = WiFi.softAPIP();
  Serial.print("AP IP adresi: ");
  Serial.println(myIP);

  server.on("/", handleRoot);
  server.on("/api/status", HTTP_GET, handleApiStatus);
  server.on("/api/customers", HTTP_GET, handleGetCustomers);
  server.on("/api/customers", HTTP_POST, handleAddCustomer);
  server.on("/api/customers", HTTP_DELETE, handleDeleteCustomer);
  server.on("/api/records", HTTP_POST, handleAddMilkRecord);
  server.onNotFound(handleNotFound);

  // Load data from files
  loadCustomersFromFile();
  loadMilkRecordsFromFile();

  server.begin();
  Serial.println("HTTP sunucusu baslatildi.");
}

void loop() {
  server.handleClient();
}

// --- File Operations ---

void saveCustomersToFile() {
  DynamicJsonDocument doc(2048);
  JsonArray array = doc.to<JsonArray>();

  for (const auto& customer : customers) {
    JsonObject obj = array.createNestedObject();
    obj["id"] = customer.id;
    obj["name"] = customer.name;
    obj["address"] = customer.address;
    obj["phone"] = customer.phone;
  }

  File file = SPIFFS.open("/customers.json", "w");
  if (!file) {
    Serial.println("Failed to open customers.json for writing");
    return;
  }
  serializeJson(doc, file);
  file.close();
  Serial.println("Customers saved to file.");
}

void loadCustomersFromFile() {
  File file = SPIFFS.open("/customers.json", "r");
  if (!file) {
    Serial.println("customers.json not found. Creating with sample data.");
    // Add some sample customers if file doesn't exist
    customers.push_back({"1", "Ahmet Yilmaz", "Ankara", "5551234567"});
    customers.push_back({"2", "Ayse Kaya", "Istanbul", "5557654321"});
    saveCustomersToFile();
    return;
  }

  DynamicJsonDocument doc(2048);
  DeserializationError error = deserializeJson(doc, file);
  if (error) {
    Serial.println("Failed to parse customers.json");
    file.close();
    return;
  }

  JsonArray array = doc.as<JsonArray>();
  customers.clear();
  for (JsonObject obj : array) {
    customers.push_back({
      obj["id"].as<String>(),
      obj["name"].as<String>(),
      obj["address"].as<String>(),
      obj["phone"].as<String>()
    });
  }
  file.close();
  Serial.println("Customers loaded from file.");
}

void saveMilkRecordsToFile() {
  DynamicJsonDocument doc(4096); // Larger buffer for records
  JsonArray array = doc.to<JsonArray>();

  for (const auto& record : milkRecords) {
    JsonObject obj = array.createNestedObject();
    obj["customerId"] = record.customerId;
    obj["amount"] = record.amount;
    obj["timestamp"] = record.timestamp;
  }

  File file = SPIFFS.open("/milk_records.json", "w");
  if (!file) {
    Serial.println("Failed to open milk_records.json for writing");
    return;
  }
  serializeJson(doc, file);
  file.close();
  Serial.println("Milk records saved to file.");
}

void loadMilkRecordsFromFile() {
  File file = SPIFFS.open("/milk_records.json", "r");
  if (!file) {
    Serial.println("milk_records.json not found. Starting with empty list.");
    return;
  }

  DynamicJsonDocument doc(4096);
  DeserializationError error = deserializeJson(doc, file);
  if (error) {
    Serial.println("Failed to parse milk_records.json");
    file.close();
    return;
  }

  JsonArray array = doc.as<JsonArray>();
  milkRecords.clear();
  for (JsonObject obj : array) {
    milkRecords.push_back({
      obj["customerId"].as<String>(),
      obj["amount"].as<float>(),
      obj["timestamp"].as<String>()
    });
  }
  file.close();
  Serial.println("Milk records loaded from file.");
}
