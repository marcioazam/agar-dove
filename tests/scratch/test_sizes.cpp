#include <iostream>
#include "shared/protocol.hpp"
#include "src/network/protocol/protocol.hpp"

int main() {
    std::cout << "=== Client Protocol Sizes (shared/protocol.hpp) ===" << std::endl;
    std::cout << "MessageHeader: " << sizeof(agar::protocol::MessageHeader) << " bytes" << std::endl;
    std::cout << "JoinRequest: " << sizeof(agar::protocol::JoinRequest) << " bytes" << std::endl;
    std::cout << "JoinAccept: " << sizeof(agar::protocol::JoinAccept) << " bytes" << std::endl;
    std::cout << "InputMessage: " << sizeof(agar::protocol::InputMessage) << " bytes" << std::endl;

    std::cout << "\n=== Server Protocol Sizes (src/network/protocol/protocol.hpp) ===" << std::endl;
    std::cout << "ProtocolHeader: " << sizeof(agar::ProtocolHeader) << " bytes" << std::endl;
    std::cout << "JoinRequest: " << sizeof(agar::JoinRequest) << " bytes" << std::endl;
    std::cout << "JoinAccept: " << sizeof(agar::JoinAccept) << " bytes" << std::endl;
    std::cout << "Input: " << sizeof(agar::Input) << " bytes" << std::endl;

    return 0;
}
