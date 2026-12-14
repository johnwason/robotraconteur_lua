// Copyright 2026 the robotraconteur_lua authors. SPDX-License-Identifier: Apache-2.0
//
// Lua handle to a node (wrapped by SWIG, CLAUDE.md D1). Several handles can refer to the same
// node; they share its NodeEntry. Destroying a handle never shuts the node down: owned nodes
// are shut down by node:shutdown() or when their lua_State closes.
#pragma once

#include "rrlua/context.hpp"
#include "rrlua/guard.hpp"

#include <memory>
#include <string>

namespace rl
{

class Client;
class Service;
class Subscription;

class Node
{
  public:
    explicit Node(std::shared_ptr<NodeEntry> entry);

    std::string getNodeName();
    std::string getNodeID();
    bool isOwned();
    bool isShutdown();
    // Shut down an owned node. Raises for a borrowed node. Idempotent.
    void shutdown();

    // Connect to a service (blocking). Returns a handle owned by the caller.
    Client* connectService(lua_State* L, const std::string& url);
    // options: {username = "...", credentials = {password = "..."}}
    Client* connectService(lua_State* L, const std::string& url, rl::Arg options);

    // Subscriptions (M5): url or {urls}; type or {types} (discovery).
    Subscription* subscribeService(rl::Arg urls);
    Subscription* subscribeServiceByType(rl::Arg types);
    // Discovery: the services of a type found within timeout seconds (default 5), as tables
    // {name, nodeName, nodeID, rootObjectType, urls = {...}}. Waits with the pump.
    rl::Ret findServiceByType(lua_State* L, const std::string& type);
    rl::Ret findServiceByType(lua_State* L, const std::string& type, double timeout);

    // Server (M4).
    std::string registerServiceType(const std::string& def);
    int startTcpServer(int port);
    Service* registerService(lua_State* L, const std::string& name, const std::string& type, rl::Arg handlers);
    // options: {users = "<password file text>", policies = {requirevaliduser = "true", ...}}
    Service* registerService(lua_State* L, const std::string& name, const std::string& type, rl::Arg handlers,
                             rl::Arg options);

    // JSON (rr_lua_core/src/json.cpp): encode a value packed as type, or decode one. Named types
    // resolve through the service types registered with this node, and those pulled by
    // options.client. options: {client = c, indent = n, useBase64 = b,
    // base64ArrayLengthThreshold = n, embedServiceDefinitions = b}
    std::string jsonEncode(lua_State* L, rl::Arg value, const std::string& type);
    std::string jsonEncode(lua_State* L, rl::Arg value, const std::string& type, rl::Arg options);
    rl::Ret jsonDecode(lua_State* L, const std::string& json, const std::string& type);
    rl::Ret jsonDecode(lua_State* L, const std::string& json, const std::string& type, rl::Arg options);
    std::string jsonEncodeDocument(lua_State* L, rl::Arg value, const std::string& type);
    std::string jsonEncodeDocument(lua_State* L, rl::Arg value, const std::string& type, rl::Arg options);
    // Pushes the value and the type stated by the document.
    rl::Ret jsonDecodeDocument(lua_State* L, const std::string& json);
    rl::Ret jsonDecodeDocument(lua_State* L, const std::string& json, rl::Arg options);

    std::shared_ptr<NodeEntry> entry() const { return entry_; }

    // The node, or an exception if it has been shut down through this binding.
    RR_SHARED_PTR<RobotRaconteur::RobotRaconteurNode> rr_node();

  private:
    std::shared_ptr<NodeEntry> entry_;
};

} // namespace rl
