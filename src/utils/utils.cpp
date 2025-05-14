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

#include <unistd.h>
#include <deque>
#include <vector>
#include "utils.h"
#include "sysrepo.h"

struct lyd_path_pred {
    const char *key;
    std::string value;
};

struct lyd_path_elem {
    const char *name;
    const char *module_name;
    std::vector<lyd_path_pred> predicates;
};

// Construct a gnmi::Path for a given libyang data node
void node_get_gnmi_path(libyang::DataNode node, gnmi::Path &gnmi_path)
{
  gnmi_path.set_origin("rfc7951");

  std::deque<lyd_path_elem> elems;

  for (std::optional<libyang::DataNode> opt = node; opt; opt = opt->parent()) {
    auto iter = *opt;
    auto raw_node = libyang::getRawNode(iter);
    lyd_path_elem curr;

    curr.name = LYD_NAME(raw_node);

    auto mod = lyd_node_module(raw_node);
    if (mod) {
      curr.module_name = mod->name;
    }

    // find predicates for lists
    if (!iter.isOpaque() && (iter.schema().nodeType() == libyang::NodeType::List)) {
      // if the list has children, remember the keys.
      if (auto child = iter.child()) {
        for (auto c : child->siblings()) {
          if (!c.isTerm()) {
            continue;
          }

          auto cs = c.schema();
          if (cs.nodeType() == libyang::NodeType::Leaf && cs.asLeaf().isKey()) {
            curr.predicates.push_back(lyd_path_pred {
                    LYD_NAME(getRawNode(c)),
                    c.asTerm().valueStr()
                    }
                );
          }
        }
      }
    }
    elems.emplace_front(std::move(curr));

    // suppress module name prefix in child if it is same as parent.
    if (elems.size() > 1) {
      auto &childElem = elems[1];
      auto &parentElem = elems.front();
      if (childElem.module_name == parentElem.module_name) {
        childElem.module_name = {};
      }
    }
  }

  // fill the gNMI Path structure
  for (auto &curr : elems) {
    auto gnmi_path_elem = gnmi_path.add_elem();

    if (curr.module_name) {
      gnmi_path_elem->set_name(std::string(curr.module_name) + ":" + curr.name);
    } else {
      gnmi_path_elem->set_name(curr.name);
    }

    // add predicates if any
    auto key_map = gnmi_path_elem->mutable_key();
    for (auto &pred : curr.predicates) {
      (*key_map)[pred.key] = pred.value;
    }
  }
}

