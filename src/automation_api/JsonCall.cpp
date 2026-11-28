#include "JsonCall.h"

#include "HandlerSupport.h"

#include <google/protobuf/descriptor.h>
#include <google/protobuf/dynamic_message.h>
#include <google/protobuf/util/json_util.h>

#include <memory>

namespace resonant::automation_api {

namespace pb = ::google::protobuf;

namespace {

// "/resonant.v1.SceneService/GetObject" -> the method's descriptor in the generated pool.
const pb::MethodDescriptor* methodDescriptor(const std::string& method)
{
    if (method.size() < 4 || method.front() != '/')
        return nullptr;
    const auto slash = method.find('/', 1);
    if (slash == std::string::npos)
        return nullptr;
    const std::string service = method.substr(1, slash - 1), name = method.substr(slash + 1);
    const pb::ServiceDescriptor* s = pb::DescriptorPool::generated_pool()->FindServiceByName(service);
    return s ? s->FindMethodByName(name) : nullptr;
}

std::string toJson(const pb::Message& message)
{
    std::string out;
    pb::util::JsonPrintOptions options;
    options.preserve_proto_field_names = true;
    (void)pb::util::MessageToJsonString(message, &out, options);
    return out;
}

JsonReply errorJson(int status, const std::string& error)
{
    v1::Error e;
    JsonReply r;
    r.status = status;
    r.json = e.ParseFromString(error) ? toJson(e) : "{\"message\": \"" + error + "\"}";
    return r;
}

JsonReply refusal(services::ErrorCode code, const std::string& message)
{
    const Reply r = detail::failure(services::ServiceError::make(code, message), {});
    return errorJson(r.status, r.error);
}

// The serialized request, or a refusal.
bool requestBytes(const pb::MethodDescriptor* m, const std::string& requestJson, std::string& bytes, JsonReply& refused)
{
    pb::DynamicMessageFactory factory;
    std::unique_ptr<pb::Message> request(factory.GetPrototype(m->input_type())->New());
    pb::util::JsonParseOptions options;
    const std::string json = requestJson.empty() ? "{}" : requestJson;
    if (const auto status = pb::util::JsonStringToMessage(json, request.get(), options); !status.ok()) {
        refused = refusal(services::ErrorCode::InvalidArgument,
                          "the request is not valid JSON for " + std::string(m->input_type()->full_name()) + ": " + std::string(status.message()));
        return false;
    }
    request->SerializeToString(&bytes);
    return true;
}

std::string responseJson(const pb::Descriptor* type, const std::string& bytes)
{
    pb::DynamicMessageFactory factory;
    std::unique_ptr<pb::Message> response(factory.GetPrototype(type)->New());
    response->ParseFromString(bytes);
    return toJson(*response);
}

}  // namespace

JsonReply callJson(Dispatcher& dispatcher, const std::string& method, const std::string& requestJson, services::Interface source)
{
    const pb::MethodDescriptor* m = methodDescriptor(method);
    if (!m || !dispatcher.method(method))
        return refusal(services::ErrorCode::Unimplemented, "the method '" + method + "' does not exist (resonant-automation methods lists them)");
    if (m->server_streaming())
        return refusal(services::ErrorCode::InvalidArgument, "'" + method + "' is a streaming method");
    std::string bytes;
    JsonReply refused;
    if (!requestBytes(m, requestJson, bytes, refused))
        return refused;
    const Reply r = dispatcher.call(method, bytes, source);
    if (r.status != 0)
        return errorJson(r.status, r.error);
    return {0, responseJson(m->output_type(), r.payload)};
}

JsonReply streamJson(Dispatcher& dispatcher, const std::string& method, const std::string& requestJson, services::Interface source,
                     const std::function<bool(const std::string&)>& onItem, const std::atomic<bool>* stop)
{
    const pb::MethodDescriptor* m = methodDescriptor(method);
    if (!m || !dispatcher.method(method))
        return refusal(services::ErrorCode::Unimplemented, "the method '" + method + "' does not exist (resonant-automation methods lists them)");
    if (!m->server_streaming())
        return refusal(services::ErrorCode::InvalidArgument, "'" + method + "' is not a streaming method");
    std::string bytes;
    JsonReply refused;
    if (!requestBytes(m, requestJson, bytes, refused))
        return refused;
    const pb::Descriptor* type = m->output_type();
    const Reply r = dispatcher.stream(
        method, bytes, source,
        [&](const std::string& message) {
            if (message.empty())
                return true;  // a liveness check: the caller is in this process
            return onItem(responseJson(type, message));
        },
        stop);
    if (r.status != 0)
        return errorJson(r.status, r.error);
    return {0, "{}"};
}

}  // namespace resonant::automation_api
