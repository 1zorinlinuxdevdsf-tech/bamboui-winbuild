// Copyright 2026 BamboUI Contributors
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.
//
// SPDX-License-Identifier: Apache-2.0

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
