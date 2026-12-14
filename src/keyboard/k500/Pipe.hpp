#pragma once

#include <Geode/Result.hpp>
#include <matjson.hpp>
#include <string>

namespace ambient::k500 {

std::string defaultPipeName();

geode::Result<matjson::Value> request(std::string const& pipe, matjson::Value const& message);

}
