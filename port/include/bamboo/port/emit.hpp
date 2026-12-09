#pragma once
// IR -> BamboUI C++ (fluent Element code).

#include <bamboo/port/ir.hpp>
#include <bamboo/port/registry.hpp>
#include <bamboo/port/report.hpp>

#include <string>

namespace bamboo::port {

struct EmitOptions {
    std::string function_name = "build_port";
    std::string source;      // original file, quoted in the generated header
    bool components = false;  // use native components when the tag maps to one
};

std::string emit_cpp(const IRNode& root, const Registry& registry, const Report& report,
                     const EmitOptions& options);

} // namespace bamboo::port
