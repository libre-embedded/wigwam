#include <chrono>
#include <iostream>

int main()
{
    auto now = std::chrono::system_clock::now();
    auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(
                            now.time_since_epoch())
                            .count();
    std::cout << "Current time in milliseconds: " << milliseconds << std::endl;
    return 0;
}
