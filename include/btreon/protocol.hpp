#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace btreon {

    enum class Operation : std::uint8_t {
        PUT = 1,
        GET = 2,
        DELETE_KEY = 3
    };

    enum class Status : std::uint8_t {
        OK = 0,
        NOT_FOUND = 1,
        ERROR = 2
    };

    struct Request {
        Operation operation;
        std::string key;
        std::string value;
    };

    struct Response {
        Status status;
        std::string value;
    };

    std::vector<std::uint8_t> encodeRequest(const Request& request);
    Request decodeRequest(const std::vector<std::uint8_t>& input);

    std::vector<std::uint8_t> encodeResponse(const Response& response);
    Response decodeResponse(const std::vector<std::uint8_t>& input); 

} // namespace btreon