#include <iostream>
#include <vector>
#include <cstddef>
#include <unordered_map>
#include <string>

int main() {
    std::cout << "ARM64 编译测试" << std::endl;
    
    // 测试基本类型
    std::cout << "sizeof(size_t): " << sizeof(size_t) << std::endl;
    std::cout << "sizeof(void*): " << sizeof(void*) << std::endl;
    
    // 测试标准库
    std::vector<int> vec = {1, 2, 3, 4, 5};
    std::cout << "Vector 测试: ";
    for (int v : vec) {
        std::cout << v << " ";
    }
    std::cout << std::endl;
    
    // 测试unordered_map
    std::unordered_map<int, std::string> map;
    map[1] = "one";
    map[2] = "two";
    std::cout << "Unordered_map 测试: " << map[1] << ", " << map[2] << std::endl;
    
    // 检查架构
    #ifdef __aarch64__
        std::cout << "编译架构: ARM64" << std::endl;
    #endif
    
    return 0;
}
