
#include "btreon/protocol.hpp"

#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>
#include <utility>

namespace btreon {

namespace {

constexpr std::uint32_t MAX_FIELD_SIZE = 1024 * 1024;
constexpr std::uint32_t REQUEST_HEADER_SIZE = 9;

void writeU32(std::vector<std::uint8_t>& output, std::uint32_t value) {
    output.push_back(static_cast<std::uint8_t>((value >> 24) & 0xFF));
    output.push_back(static_cast<std::uint8_t>((value >> 16) & 0xFF));
    output.push_back(static_cast<std::uint8_t>((value >> 8) & 0xFF));
    output.push_back(static_cast<std::uint8_t>(value & 0xFF));
}

std::uint32_t readU32(const std::vector<std::uint8_t>& input,
                      std::size_t& offset) {
    if (input.size() - offset < 4) {
        throw std::runtime_error("Incomplete uint32 field");
    }

    std::uint32_t value = 0;

    for (int i = 0; i < 4; ++i) {
        value = (value << 8) | input[offset++];
    }

    return value;
}

void validateFieldSize(std::size_t size) {
    if (size > MAX_FIELD_SIZE) {
        throw std::runtime_error("Protocol field too large");
    }
}

} // namespace

std::vector<std::uint8_t> encodeRequest(const Request& request) {
    validateFieldSize(request.key.size());
    validateFieldSize(request.value.size());

    if (request.operation != Operation::PUT &&
        request.operation != Operation::GET &&
        request.operation != Operation::DELETE_KEY) {
        throw std::runtime_error("Invalid operation");
    }

    if (request.operation != Operation::PUT && !request.value.empty()) {
        throw std::runtime_error("Only PUT accepts a value");
    }

    const std::uint32_t key_size =
        static_cast<std::uint32_t>(request.key.size());

    const std::uint32_t value_size =
        static_cast<std::uint32_t>(request.value.size());

    const std::uint32_t payload_size =
        REQUEST_HEADER_SIZE + key_size + value_size;

    std::vector<std::uint8_t> output;
    output.reserve(4 + payload_size);

    writeU32(output, payload_size);
    output.push_back(static_cast<std::uint8_t>(request.operation));
    writeU32(output, key_size);
    writeU32(output, value_size);

    for (unsigned char byte : request.key) {
        output.push_back(byte);
    }

    for (unsigned char byte : request.value) {
        output.push_back(byte);
    }

    return output;
}

Request decodeRequest(const std::vector<std::uint8_t>& input) {
    if (input.size() < 4) {
        throw std::runtime_error("Incomplete frame header");
    }

    std::size_t offset = 0;
    const std::uint32_t payload_size = readU32(input, offset);

    if (payload_size > 2 * MAX_FIELD_SIZE + REQUEST_HEADER_SIZE) {
        throw std::runtime_error("Request frame too large");
    }

    if (input.size() != 4ULL + payload_size) {
        throw std::runtime_error("Invalid request frame length");
    }

    if (payload_size < REQUEST_HEADER_SIZE) {
        throw std::runtime_error("Request payload too small");
    }

    const auto raw_operation = input[offset++];

    if (raw_operation < static_cast<std::uint8_t>(Operation::PUT) ||
        raw_operation > static_cast<std::uint8_t>(Operation::DELETE_KEY)) {
        throw std::runtime_error("Unknown operation");
    }

    const auto operation = static_cast<Operation>(raw_operation);

    const std::uint32_t key_size = readU32(input, offset);
    const std::uint32_t value_size = readU32(input, offset);

    validateFieldSize(key_size);
    validateFieldSize(value_size);

    if (static_cast<std::uint64_t>(key_size) + value_size !=
        input.size() - offset) {
        throw std::runtime_error("Key/value length mismatch");
    }

    Request request{
        operation,
        std::string(
            reinterpret_cast<const char*>(input.data() + offset),
            key_size
        ),
        {}
    };

    offset += key_size;

    request.value.assign(
        reinterpret_cast<const char*>(input.data() + offset),
        value_size
    );

    if (operation != Operation::PUT && value_size != 0) {
        throw std::runtime_error("Unexpected value for operation");
    }

    return request;
}

std::vector<std::uint8_t> encodeResponse(const Response& response) {
    constexpr std::uint32_t HEADER_SIZE = 5;
    constexpr std::uint32_t MAX_VALUE_SIZE = 1024 * 1024;

    if (response.value.size() > MAX_VALUE_SIZE) {
        throw std::runtime_error("Response value too large");
    }

    if (response.status != Status::OK &&
        response.status != Status::NOT_FOUND &&
        response.status != Status::ERROR) {
        throw std::runtime_error("Invalid response status");
    }

    if (response.status != Status::OK && !response.value.empty()) {
        throw std::runtime_error("Unexpected response value");
    }

    std::uint32_t value_size =
        static_cast<std::uint32_t>(response.value.size());

    std::uint32_t payload_size = HEADER_SIZE + value_size;

    std::vector<std::uint8_t> output;
    output.reserve(4 + payload_size);

    writeU32(output, payload_size);
    output.push_back(static_cast<std::uint8_t>(response.status));
    writeU32(output, value_size);

    for (unsigned char byte : response.value) {
        output.push_back(byte);
    }

    return output;
}

Response decodeResponse(const std::vector<std::uint8_t>& input) {
    constexpr std::uint32_t HEADER_SIZE = 5;
    constexpr std::uint32_t MAX_VALUE_SIZE = 1024 * 1024;

    if (input.size() < 4) {
        throw std::runtime_error("Incomplete response frame");
    }

    std::size_t offset = 0;
    const std::uint32_t payload_size = readU32(input, offset);

    if (payload_size < HEADER_SIZE ||
        payload_size > HEADER_SIZE + MAX_VALUE_SIZE ||
        input.size() != 4ULL + payload_size) {
        throw std::runtime_error("Invalid response frame size");
    }

    const auto raw_status = input[offset++];

    if (raw_status > static_cast<std::uint8_t>(Status::ERROR)) {
        throw std::runtime_error("Invalid response status");
    }

    const auto status = static_cast<Status>(raw_status);
    const std::uint32_t value_size = readU32(input, offset);

    if (value_size > MAX_VALUE_SIZE ||
        value_size != input.size() - offset) {
        throw std::runtime_error("Invalid response value length");
    }

    if (status != Status::OK && value_size != 0) {
        throw std::runtime_error("Unexpected response value");
    }

    std::string value(
        reinterpret_cast<const char*>(input.data() + offset),
        value_size
    );

    return Response{status, std::move(value)};
}

} // namespace btreon
