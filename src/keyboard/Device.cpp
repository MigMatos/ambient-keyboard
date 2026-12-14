#include "Device.hpp"

namespace ambient {

namespace k500 {
std::unique_ptr<Device> createK500();
}

std::unique_ptr<Device> createDevice(std::string_view id) {
    if (id == "k500") return k500::createK500();
    return nullptr;
}

}
