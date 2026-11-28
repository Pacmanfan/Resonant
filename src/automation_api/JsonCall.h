// The JSON form of a call (REQ-CHAT-20261128-003, ADR-000235). The command
// line (resonant-automation call) uses it. A request in the proto3 JSON
// mapping is converted to the method's request message and handed to the
// same Dispatcher every other caller uses. The response, or each streamed
// message, is converted back to JSON. There is no second implementation of
// any method.
#pragma once

#include "Dispatcher.h"

#include <atomic>
#include <functional>
#include <string>

namespace resonant::automation_api {

struct JsonReply {
    int status = 0;     // gRPC status code; 0 = OK
    std::string json;   // the response (OK), or the resonant.v1.Error, as JSON
};

// A unary call. A request that is not valid JSON for the method's request type is refused (status 3).
JsonReply callJson(Dispatcher& dispatcher, const std::string& method, const std::string& requestJson, services::Interface source);
// A streaming call: `onItem` receives each message as one line of JSON and returns false to stop.
JsonReply streamJson(Dispatcher& dispatcher, const std::string& method, const std::string& requestJson, services::Interface source,
                     const std::function<bool(const std::string&)>& onItem, const std::atomic<bool>* stop = nullptr);

}  // namespace resonant::automation_api
