/*
 * Copyright 2020 Yohan Pipereau
 * Copyright 2025 Graphiant Inc.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#ifndef _UTILS_H
#define _UTILS_H

#include <chrono>
#include <string>
#include <stdexcept>
#include <libyang-cpp/DataNode.hpp>
#include <proto/gnmi.grpc.pb.h>

using std::chrono::system_clock;
using std::chrono::duration_cast;
using std::chrono::nanoseconds;

/* Get current time since epoch in nanosec */
inline uint64_t get_time_nanosec()
{
  nanoseconds ts;
  ts = duration_cast<nanoseconds>(system_clock::now().time_since_epoch());

  return ts.count();
}

// We don't conform to the gNMI spec in that namespaces on paths are
// required on input and generated on output, so to signal that deviation
// and leave the door open to supporting a gNMI-compliant mode later and
// interoperating with standard gNMI clients we enforce the origin to be set
inline void gnmi_check_origin(const gnmi::Path& prefix, const gnmi::Path &path)
{
  if (prefix.elem_size() > 0) {
    if (prefix.origin().compare("rfc7951"))
      throw std::invalid_argument("prefix must contain origin of \"rfc7951\" rather than \"" + prefix.origin() + "\"");
  } else if (path.origin().compare("rfc7951"))
      throw std::invalid_argument("path must contain origin of \"rfc7951\" rather than \"" + path.origin() + "\"");
}

/* Conversion methods between xpaths and gNMI paths */
inline std::string gnmi_to_xpath(const gnmi::Path& path)
{
  std::string str = "";

  // This form is most convenient for sysrepo get operations and sysrepo
  // set operations require special handling
  if (path.elem_size() <= 0)
    return "/*";

  //iterate over the list of PathElem of a gNMI path
  for (auto &node : path.elem()) {
    str += "/";

    if (node.name().compare("..") == 0)
      throw std::invalid_argument("Relative paths not allowed");

    str += node.name();
    for (auto key : node.key()) {
      // YANG 1.1 uses XPath 1.0 and it doesn't support escaping quotes:
      // >   	Literal	   ::=   	'"' [^"]* '"'
      // >                    | "'" [^']* "'"
      // Therefore, to avoid being able to inject potentially harmful user defined queries, reject values with both double quotes and single quote.
      if ((key.second.find('\"') != std::string::npos) &&
	  (key.second.find('\'') != std::string::npos))
        throw std::invalid_argument("Double quotes AND single quote in values not allowed");
      // Use " as delimiter unless it's present then use ' as delimiter
      auto delim = (key.second.find('\"') != std::string::npos) ? '\'' : '\"';
      str += "[" + key.first + "=" + delim + key.second + delim + "]";
    }
  }

  return str;
}

// Parse XPath-like string in gnmi::Path
// Assumes that the path is well-formed (i.e. hasn't come from the client)
void node_get_gnmi_path(libyang::DataNode node, gnmi::Path &gnmi_path);

// Compare two gNMI paths, ignoring their targets
inline bool gnmi_path_equals(const gnmi::Path& path1, const gnmi::Path& path2)
{
  if (path1.origin() != path2.origin())
    return false;
  if (path1.elem_size() != path2.elem_size())
    return false;
  for (auto i = 0; i < path1.elem_size(); i++) {
    if (path1.elem(i).name() != path2.elem(i).name())
      return false;
    if (path1.elem(i).key_size() != path2.elem(i).key_size())
      return false;
    for (auto key_val1 : path1.elem(i).key()) {
      if (!path2.elem(i).key().contains(key_val1.first))
        return false;
      auto val2 = path2.elem(i).key().at(key_val1.first);
      if (key_val1.second != val2)
        return false;
    }
  }
  return true;
}

#endif // _UTILS_H
