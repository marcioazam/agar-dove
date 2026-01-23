#include <iostream>
#include <string>
#include <memory>

namespace agar {

enum class ExitCode : int {
    Success = 0,
    InvalidArguments = 1
};

class GameClient {
public:
    GameClient() = default;
    bool Initialize() { return true; }
    void Run() { std::cout << "Running..." << std::endl; }
    void Shutdown() { std::cout << "Shutdown..." << std::endl; }
};

}

int main() {
    agar::GameClient client;
    client.Initialize();
    client.Run();
    client.Shutdown();
    return static_cast<int>(agar::ExitCode::Success);
}