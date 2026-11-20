// Copyright 2026 the robotraconteur_lua authors. SPDX-License-Identifier: Apache-2.0
//
// Server side (M4). A Lua service object is a LuaServiceObject (an RRObject with its object
// type and a table of Lua handlers); RR serves it through LuaServiceSkel. Property and function
// requests arrive on RR threads, are queued to the owning state, and are answered after its
// pump runs the handler (the MEX model, CLAUDE.md "Server members and threading"). RR threads
// never wait for Lua here: a request that cannot be queued is answered with an error at once.
//
// Handlers: registerService(name, type, handlers) where handlers is a table with
//   getProperty(name) -> value, setProperty(name, value), callFunction(name, ...) -> value.
// A missing handler answers with an error. Lua errors are returned to the client.
#pragma once

#include "rrlua/context.hpp"
#include "rrlua/guard.hpp"
#include "rrlua/node.hpp"

#include <RobotRaconteur.h>

#include <boost/thread/mutex.hpp>

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace rl
{

class LuaServiceSkel;

class LuaServiceObject : public RobotRaconteur::RRObject
{
  public:
    LuaServiceObject(const RR_SHARED_PTR<RobotRaconteur::ServiceEntryDefinition>& type,
                     std::weak_ptr<DispatchQueue> queue, std::shared_ptr<LuaHandlers> handlers);

    std::string RRType() RR_OVERRIDE { return type_name; }

    RR_SHARED_PTR<RobotRaconteur::ServiceEntryDefinition> type;
    std::string type_name; // qualified
    std::weak_ptr<DispatchQueue> queue;
    std::shared_ptr<LuaHandlers> handlers; // callbacks["handlers"] = the handler table

    // Objref registry (any thread): children declared from Lua, served by GetSubObj.
    void set_child(const std::string& name, const std::string& index, const RR_SHARED_PTR<LuaServiceObject>& o);
    RR_SHARED_PTR<LuaServiceObject> child(const std::string& name, const std::string& index);

    // Skels serving this object (for events).
    void add_skel(const RR_SHARED_PTR<LuaServiceSkel>& s);
    std::vector<RR_SHARED_PTR<LuaServiceSkel> > skels();

  private:
    boost::mutex m_;
    std::map<std::string, RR_SHARED_PTR<LuaServiceObject> > children_;
    std::vector<RR_WEAK_PTR<LuaServiceSkel> > skels_;
};

class LuaServiceSkel : public RobotRaconteur::ServiceSkel
{
  public:
    void Init(boost::string_ref s, const RR_SHARED_PTR<RobotRaconteur::RRObject>& o,
              const RR_SHARED_PTR<RobotRaconteur::ServerContext>& c) RR_OVERRIDE;
    RR_INTRUSIVE_PTR<RobotRaconteur::MessageEntry> CallGetProperty(
        const RR_INTRUSIVE_PTR<RobotRaconteur::MessageEntry>& m) RR_OVERRIDE;
    RR_INTRUSIVE_PTR<RobotRaconteur::MessageEntry> CallSetProperty(
        const RR_INTRUSIVE_PTR<RobotRaconteur::MessageEntry>& m) RR_OVERRIDE;
    RR_INTRUSIVE_PTR<RobotRaconteur::MessageEntry> CallFunction(
        const RR_INTRUSIVE_PTR<RobotRaconteur::MessageEntry>& m) RR_OVERRIDE;
    RR_SHARED_PTR<RobotRaconteur::RRObject> GetSubObj(boost::string_ref name, boost::string_ref ind) RR_OVERRIDE;
    void ReleaseCastObject() RR_OVERRIDE {}
    std::string GetObjectType() RR_OVERRIDE;

    RR_SHARED_PTR<LuaServiceObject> object();
    void send_event(const RR_INTRUSIVE_PTR<RobotRaconteur::MessageEntry>& m) { SendEvent(m); }

    // Answer a queued request (any thread). Exactly one of value and err is set (value may be
    // null for a set or a void function).
    enum class Kind
    {
        get,
        set,
        function
    };
    static void answer(Kind kind, const RR_WEAK_PTR<RobotRaconteur::ServiceSkel>& skel,
                       const RR_INTRUSIVE_PTR<RobotRaconteur::MessageElement>& value,
                       const RR_SHARED_PTR<RobotRaconteur::RobotRaconteurException>& err,
                       const RR_INTRUSIVE_PTR<RobotRaconteur::MessageEntry>& m,
                       const RR_SHARED_PTR<RobotRaconteur::ServerEndpoint>& ep);

  private:
    RR_INTRUSIVE_PTR<RobotRaconteur::MessageEntry> queue_request(Kind kind,
                                                                 const RR_INTRUSIVE_PTR<RobotRaconteur::MessageEntry>& m);
    RR_WEAK_PTR<LuaServiceObject> obj_;
};

// Lua handle to a registered service, or to an object in its objref registry (SWIG).
class Service
{
  public:
    Service(std::shared_ptr<NodeEntry> node, std::string name, RR_SHARED_PTR<LuaServiceObject> obj, bool root);

    std::string getName();
    std::string getType();
    // svc:fireEvent(name, ...) (native, stack 1 = self): send the event to every client.
    int fire_event(lua_State* L);
    // Declare a child object served at objref `name` (with an index for indexed objrefs:
    // an integer or a string). Returns its handle.
    Service* addObjRef(lua_State* L, const std::string& name, const std::string& type, rl::Arg handlers);
    Service* addObjRef(lua_State* L, const std::string& name, rl::Arg index, const std::string& type,
                       rl::Arg handlers);
    // Close the service (root only). Idempotent.
    void close();

  private:
    Service* add_child(lua_State* L, const std::string& name, const std::string& index, const std::string& type,
                       rl::Arg handlers);
    std::shared_ptr<NodeEntry> node_;
    std::string name_;
    RR_SHARED_PTR<LuaServiceObject> obj_;
    bool root_;
    bool closed_ = false;
};

// node:registerServiceType(text) -> the service definition name
std::string register_service_type(const std::shared_ptr<NodeEntry>& node, const std::string& def);
// node:startTcpServer(port) -> the listening port
int start_tcp_server(const std::shared_ptr<NodeEntry>& node, int port);
// node:registerService(name, type, handlers)
Service* register_service(lua_State* L, const std::shared_ptr<NodeEntry>& node, const std::string& name,
                          const std::string& type, rl::Arg handlers);

} // namespace rl
