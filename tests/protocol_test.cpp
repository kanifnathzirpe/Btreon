#include "btreon/protocol.hpp"

#include <cassert>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace btreon;

void test_put_request_roundtrip() {
    Request original{
        Operation::PUT,
        "apple",
        "red"
    };

    auto encoded = encodeRequest(original);
    auto decoded = decodeRequest(encoded);

    assert(decoded.operation == original.operation);
    assert(decoded.key == original.key);
    assert(decoded.value == original.value);
}

void test_get_request_roundtrip() {
    Request original{
        Operation::GET,
        "apple",
        ""
    };

    auto decoded = decodeRequest(encodeRequest(original));

    assert(decoded.operation == Operation::GET);
    assert(decoded.key == "apple");
    assert(decoded.value.empty());
}

void test_delete_request_roundtrip() {
    Request original{
        Operation::DELETE_KEY,
        "apple",
        ""
    };

    auto decoded = decodeRequest(encodeRequest(original));

    assert(decoded.operation == Operation::DELETE_KEY);
    assert(decoded.key == "apple");
}

void test_binary_data() {
    Request original{
        Operation::PUT,
        std::string("a\0b", 3),
        std::string("x\0y", 3)
    };

    auto decoded = decodeRequest(encodeRequest(original));

    assert(decoded.key == original.key);
    assert(decoded.value == original.value);
}

void test_invalid_frame() {
    bool threw = false;

    try {
        decodeRequest({0x00, 0x00, 0x00, 0x02});
    } catch (const std::runtime_error&) {
        threw = true;
    }

    assert(threw);
}

void test_response_roundtrip() {
    Response original{
        Status::OK,
        "database response"
    };

    auto encoded = encodeResponse(original);
    auto decoded = decodeResponse(encoded);

    assert(decoded.status == original.status);
    assert(decoded.value == original.value);
}

void test_not_found_response() {
    Response original{
        Status::NOT_FOUND,
        ""
    };

    auto decoded = decodeResponse(encodeResponse(original));

    assert(decoded.status == Status::NOT_FOUND);
    assert(decoded.value.empty());
}

int main() {
    test_put_request_roundtrip();
    test_get_request_roundtrip();
    test_delete_request_roundtrip();
    test_binary_data();
    test_invalid_frame();

    test_response_roundtrip();
    test_not_found_response();
    std::cout << "ProtocolTests Passed\n";
    return 0;
}