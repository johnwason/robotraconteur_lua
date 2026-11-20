// Copyright 2026 the robotraconteur_lua authors. SPDX-License-Identifier: Apache-2.0
#include "rrlua/server.hpp"

#include "rrlua/array.hpp"
#include "rrlua/async.hpp"
#include "rrlua/client.hpp"
#include "rrlua/marshal.hpp"

#include <stdexcept>

using namespace RobotRaconteur;

namespace rl
{
namespace
{
const char* const kHandlersKey = "handlers";

template <typename T>
RR_SHARED_PTR<T> member(const RR_SHARED_PTR<ServiceEntryDefinition>& def, const std::string& name, const char* kind)
{
    for (const RR_SHARED_PTR<MemberDefinition>& m : def->Members)
        if (m->Name == name)
            if (RR_SHARED_PTR<T> t = RR_DYNAMIC_POINTER_CAST<T>(m))
                return t;
    throw MemberNotFoundException(std::string(kind) + " '" + name + "' not found in " + def->ResolveQualifiedName());
}

MarshalContext server_context(const RR_SHARED_PTR<RobotRaconteurNode>& node,
                              const RR_SHARED_PTR<ServiceEntryDefinition>& def)
{
    MarshalContext ctx;
    ctx.node = node;
    if (RR_SHARED_PTR<ServiceDefinition> sd = def->ServiceDefinition_.lock())
        ctx.defs.push_back(sd);
    return ctx;
}

RR_SHARED_PTR<ServiceEntryDefinition> find_object_type(const RR_SHARED_PTR<RobotRaconteurNode>& node,
                                                       const std::string& qualified)
{
    boost::tuple<boost::string_ref, boost::string_ref> parts = SplitQualifiedName(qualified);
    RR_SHARED_PTR<ServiceFactory> f = node->GetServiceType(parts.get<0>());
    for (const RR_SHARED_PTR<ServiceEntryDefinition>& e : f->ServiceDef()->Objects)
        if (e->Name == parts.get<1>())
            return e;
    throw ServiceException("object type " + qualified + " not found; register its service type first");
}

// The text of a Lua error as an RR error for the client.
RR_SHARED_PTR<RobotRaconteurException> lua_failure(const std::string& msg)
{
    return RR_MAKE_SHARED<OperationFailedException>(msg);
}

// One property or function request, answered on the Lua thread.
class ServerTask : public Task
{
  public:
    ServerTask(LuaServiceSkel::Kind kind, const RR_SHARED_PTR<LuaServiceSkel>& skel,
               const RR_INTRUSIVE_PTR<MessageEntry>& m, const RR_SHARED_PTR<ServerEndpoint>& ep)
        : kind_(kind), skel_(skel), m_(m), ep_(ep)
    {}

    // Dropped unrun (the state closed): answer with an error so the client does not wait.
    ~ServerTask() override
    {
        if (answered_)
            return;
        try
        {
            LuaServiceSkel::answer(kind_, skel_, RR_INTRUSIVE_PTR<MessageElement>(),
                                   RR_MAKE_SHARED<OperationAbortedException>("the Lua service's state has closed"), m_,
                                   ep_);
        }
        catch (...)
        {
        }
    }

    void run(lua_State* L) override
    {
        answered_ = true;
        RR_INTRUSIVE_PTR<MessageElement> value;
        RR_SHARED_PTR<RobotRaconteurException> err;
        try
        {
            value = invoke(L);
        }
        catch (const RobotRaconteurException& e)
        {
            err = RR_MAKE_SHARED<RobotRaconteurException>(e);
        }
        catch (const std::exception& e)
        {
            err = lua_failure(e.what());
        }
        LuaServiceSkel::answer(kind_, skel_, value, err, m_, ep_);
    }

  private:
    RR_INTRUSIVE_PTR<MessageElement> invoke(lua_State* L)
    {
        RR_SHARED_PTR<LuaServiceSkel> skel = RR_DYNAMIC_POINTER_CAST<LuaServiceSkel>(skel_.lock());
        if (!skel)
            throw OperationAbortedException("the service object was released");
        RR_SHARED_PTR<LuaServiceObject> obj = skel->object();
        std::shared_ptr<LuaHandlers> h = obj->handlers;
        auto it = h->callbacks.find(kHandlersKey);
        if (h->closed.load() || it == h->callbacks.end())
            throw OperationAbortedException("the Lua service has been closed");
        std::string name = m_->MemberName.str().to_string();
        MarshalContext ctx = server_context(skel->RRGetNode(), obj->type);
        const char* fn = kind_ == LuaServiceSkel::Kind::get   ? "getProperty"
                         : kind_ == LuaServiceSkel::Kind::set ? "setProperty"
                                                              : "callFunction";
        if (!lua_checkstack(L, 32))
            throw std::runtime_error("Lua stack overflow");
        int top = lua_gettop(L);
        lua_rawgeti(L, LUA_REGISTRYINDEX, it->second);
        lua_pushstring(L, fn);
        lua_rawget(L, -2);
        if (!lua_isfunction(L, -1))
        {
            lua_settop(L, top);
            throw MemberNotFoundException(std::string("the Lua service has no ") + fn + " handler");
        }
        lua_remove(L, -2); // the handler table
        lua_pushlstring(L, name.data(), name.size());
        RR_INTRUSIVE_PTR<MessageElement> out;
        try
        {
            switch (kind_)
            {
            case LuaServiceSkel::Kind::get: {
                RR_SHARED_PTR<PropertyDefinition> p = member<PropertyDefinition>(obj->type, name, "property");
                call_lua(L, 1, 1);
                out = pack_element(L, -1, p->Type, ctx);
                out->ElementName = "value";
                break;
            }
            case LuaServiceSkel::Kind::set: {
                RR_SHARED_PTR<PropertyDefinition> p = member<PropertyDefinition>(obj->type, name, "property");
                unpack_element(L, m_->FindElement("value"), p->Type, ctx);
                call_lua(L, 2, 0);
                break;
            }
            case LuaServiceSkel::Kind::function: {
                RR_SHARED_PTR<FunctionDefinition> f = member<FunctionDefinition>(obj->type, name, "function");
                for (const RR_SHARED_PTR<TypeDefinition>& p : f->Parameters)
                    unpack_element(L, m_->FindElement(p->Name), p, ctx);
                bool is_void = f->ReturnType->Type == DataTypes_void_t;
                call_lua(L, 1 + static_cast<int>(f->Parameters.size()), is_void ? 0 : 1);
                if (!is_void)
                {
                    out = pack_element(L, -1, f->ReturnType, ctx);
                    out->ElementName = "return";
                }
                break;
            }
            }
        }
        catch (...)
        {
            lua_settop(L, top);
            throw;
        }
        lua_settop(L, top);
        return out;
    }

    LuaServiceSkel::Kind kind_;
    RR_WEAK_PTR<ServiceSkel> skel_;
    RR_INTRUSIVE_PTR<MessageEntry> m_;
    RR_SHARED_PTR<ServerEndpoint> ep_;
    bool answered_ = false;
};
} // namespace

// ------------------------------------------------------------------------------------------
// LuaServiceObject

LuaServiceObject::LuaServiceObject(const RR_SHARED_PTR<ServiceEntryDefinition>& t, std::weak_ptr<DispatchQueue> q,
                                   std::shared_ptr<LuaHandlers> h)
    : type(t), type_name(t->ResolveQualifiedName()), queue(std::move(q)), handlers(std::move(h))
{}

void LuaServiceObject::set_child(const std::string& name, const std::string& index,
                                 const RR_SHARED_PTR<LuaServiceObject>& o)
{
    boost::mutex::scoped_lock lock(m_);
    children_[name + "[" + index + "]"] = o;
}

RR_SHARED_PTR<LuaServiceObject> LuaServiceObject::child(const std::string& name, const std::string& index)
{
    boost::mutex::scoped_lock lock(m_);
    auto it = children_.find(name + "[" + index + "]");
    return it == children_.end() ? RR_SHARED_PTR<LuaServiceObject>() : it->second;
}

void LuaServiceObject::add_skel(const RR_SHARED_PTR<LuaServiceSkel>& s)
{
    boost::mutex::scoped_lock lock(m_);
    std::vector<RR_WEAK_PTR<LuaServiceSkel> > keep;
    for (auto& w : skels_)
        if (!w.expired())
            keep.push_back(w);
    keep.push_back(s);
    skels_.swap(keep);
}

std::vector<RR_SHARED_PTR<LuaServiceSkel> > LuaServiceObject::skels()
{
    boost::mutex::scoped_lock lock(m_);
    std::vector<RR_SHARED_PTR<LuaServiceSkel> > out;
    for (auto& w : skels_)
        if (RR_SHARED_PTR<LuaServiceSkel> s = w.lock())
            out.push_back(s);
    return out;
}

// ------------------------------------------------------------------------------------------
// LuaServiceSkel

void LuaServiceSkel::Init(boost::string_ref s, const RR_SHARED_PTR<RRObject>& o, const RR_SHARED_PTR<ServerContext>& c)
{
    RR_SHARED_PTR<LuaServiceObject> obj = RR_DYNAMIC_POINTER_CAST<LuaServiceObject>(o);
    if (!obj)
        throw ServiceException("not a Lua service object");
    obj_ = obj;
    ServiceSkel::Init(s, o, c);
    obj->add_skel(RR_DYNAMIC_POINTER_CAST<LuaServiceSkel>(shared_from_this()));
}

RR_SHARED_PTR<LuaServiceObject> LuaServiceSkel::object()
{
    RR_SHARED_PTR<LuaServiceObject> o = obj_.lock();
    if (!o)
        throw OperationAbortedException("the service object was released");
    return o;
}

std::string LuaServiceSkel::GetObjectType() { return object()->type_name; }

RR_INTRUSIVE_PTR<MessageEntry> LuaServiceSkel::queue_request(Kind kind, const RR_INTRUSIVE_PTR<MessageEntry>& m)
{
    RR_SHARED_PTR<LuaServiceObject> obj = object();
    std::string name = m->MemberName.str().to_string();
    if (kind == Kind::function)
        member<FunctionDefinition>(obj->type, name, "function");
    else
        member<PropertyDefinition>(obj->type, name, "property");
    std::shared_ptr<DispatchQueue> q = obj->queue.lock();
    if (!q)
        throw OperationAbortedException("the Lua service's state has closed");
    RR_SHARED_PTR<LuaServiceSkel> self = RR_DYNAMIC_POINTER_CAST<LuaServiceSkel>(shared_from_this());
    std::unique_ptr<ServerTask> t(new ServerTask(kind, self, m, ServerEndpoint::GetCurrentEndpoint()));
    if (!q->post(std::move(t)))
        return RR_INTRUSIVE_PTR<MessageEntry>(); // the dropped task answered with an error
    return RR_INTRUSIVE_PTR<MessageEntry>();     // answered later by the task (async)
}

RR_INTRUSIVE_PTR<MessageEntry> LuaServiceSkel::CallGetProperty(const RR_INTRUSIVE_PTR<MessageEntry>& m)
{
    return queue_request(Kind::get, m);
}

RR_INTRUSIVE_PTR<MessageEntry> LuaServiceSkel::CallSetProperty(const RR_INTRUSIVE_PTR<MessageEntry>& m)
{
    return queue_request(Kind::set, m);
}

RR_INTRUSIVE_PTR<MessageEntry> LuaServiceSkel::CallFunction(const RR_INTRUSIVE_PTR<MessageEntry>& m)
{
    return queue_request(Kind::function, m);
}

RR_SHARED_PTR<RRObject> LuaServiceSkel::GetSubObj(boost::string_ref name, boost::string_ref ind)
{
    RR_SHARED_PTR<LuaServiceObject> c = object()->child(name.to_string(), ind.to_string());
    if (!c)
        throw ObjectNotFoundException("object '" + name.to_string() +
                                      (ind.empty() ? std::string() : "[" + ind.to_string() + "]") + "' not found");
    return c;
}

void LuaServiceSkel::answer(Kind kind, const RR_WEAK_PTR<ServiceSkel>& skel, const RR_INTRUSIVE_PTR<MessageElement>& value,
                            const RR_SHARED_PTR<RobotRaconteurException>& err, const RR_INTRUSIVE_PTR<MessageEntry>& m,
                            const RR_SHARED_PTR<ServerEndpoint>& ep)
{
    switch (kind)
    {
    case Kind::get:
        EndAsyncCallGetProperty(skel, value, err, m, ep);
        break;
    case Kind::set:
        EndAsyncCallSetProperty(skel, err, m, ep);
        break;
    case Kind::function:
        EndAsyncCallFunction(skel, value, err, m, ep);
        break;
    }
}

// ------------------------------------------------------------------------------------------
// Service (Lua handle)

namespace
{
std::shared_ptr<LuaHandlers> new_handlers(lua_State* L, const rl::Arg& handlers)
{
    if (lua_type(handlers.L, handlers.idx) != LUA_TTABLE)
        throw InvalidArgumentException("handlers must be a table of functions (getProperty, setProperty, "
                                       "callFunction)");
    std::shared_ptr<LuaHandlers> h = std::make_shared<LuaHandlers>();
    lua_pushvalue(L, handlers.idx);
    h->callbacks[kHandlersKey] = luaL_ref(L, LUA_REGISTRYINDEX);
    return h;
}

RR_SHARED_PTR<LuaServiceObject> new_object(lua_State* L, const std::shared_ptr<NodeEntry>& node,
                                           const std::string& type, const rl::Arg& handlers)
{
    RR_SHARED_PTR<ServiceEntryDefinition> def = find_object_type(node->node, type);
    StateContext* ctx = StateContext::require(L);
    std::shared_ptr<LuaHandlers> h = new_handlers(L, handlers);
    RR_SHARED_PTR<LuaServiceObject> obj = RR_MAKE_SHARED<LuaServiceObject>(def, ctx->queue(), h);
    h->owner = boost::weak_ptr<void>(obj);
    ctx->track(h);
    return obj;
}
} // namespace

Service::Service(std::shared_ptr<NodeEntry> node, std::string name, RR_SHARED_PTR<LuaServiceObject> obj, bool root)
    : node_(std::move(node)), name_(std::move(name)), obj_(std::move(obj)), root_(root)
{}

std::string Service::getName() { return name_; }

std::string Service::getType() { return obj_->type_name; }

int Service::fire_event(lua_State* L)
{
    if (lua_type(L, 2) != LUA_TSTRING)
        throw InvalidArgumentException("fireEvent: the first argument must be the event name");
    std::string name = lua_tostring(L, 2);
    if (closed_ || node_->shutdown)
        throw InvalidOperationException("the service has been closed");
    RR_SHARED_PTR<EventDefinition> ev = member<EventDefinition>(obj_->type, name, "event");
    int nargs = lua_gettop(L) - 2;
    if (nargs != static_cast<int>(ev->Parameters.size()))
        throw InvalidArgumentException("event '" + name + "' takes " + std::to_string(ev->Parameters.size()) +
                                       " arguments, got " + std::to_string(nargs));
    MarshalContext ctx = server_context(node_->node, obj_->type);
    std::vector<RR_INTRUSIVE_PTR<MessageElement> > args;
    for (int i = 0; i < nargs; ++i)
    {
        RR_INTRUSIVE_PTR<MessageElement> el = pack_element(L, 3 + i, ev->Parameters[i], ctx);
        el->ElementName = ev->Parameters[i]->Name;
        args.push_back(el);
    }
    for (const RR_SHARED_PTR<LuaServiceSkel>& s : obj_->skels())
    {
        RR_INTRUSIVE_PTR<MessageEntry> m = CreateMessageEntry(MessageEntryType_EventReq, name);
        for (const RR_INTRUSIVE_PTR<MessageElement>& a : args)
            m->AddElement(a);
        try
        {
            s->send_event(m);
        }
        catch (const std::exception&)
        {
            // A skel being released while the event is sent: skip it.
        }
    }
    return 0;
}

Service* Service::add_child(lua_State* L, const std::string& name, const std::string& index, const std::string& type,
                            rl::Arg handlers)
{
    if (closed_ || node_->shutdown)
        throw InvalidOperationException("the service has been closed");
    RR_SHARED_PTR<ObjRefDefinition> d = member<ObjRefDefinition>(obj_->type, name, "objref");
    bool indexed = d->ArrayType != DataTypes_ArrayTypes_none || d->ContainerType != DataTypes_ContainerTypes_none;
    if (indexed && index.empty())
        throw InvalidArgumentException("objref '" + name + "' is indexed; give an index");
    if (!indexed && !index.empty())
        throw InvalidArgumentException("objref '" + name + "' is not indexed");
    std::string qualified = type;
    if (qualified.find('.') == std::string::npos)
    {
        RR_SHARED_PTR<ServiceDefinition> sd = obj_->type->ServiceDefinition_.lock();
        qualified = (sd ? sd->Name : std::string()) + "." + type;
    }
    RR_SHARED_PTR<LuaServiceObject> o = new_object(L, node_, qualified, handlers);
    obj_->set_child(name, index, o);
    return new Service(node_, name_, o, false);
}

Service* Service::addObjRef(lua_State* L, const std::string& name, const std::string& type, rl::Arg handlers)
{
    return add_child(L, name, std::string(), type, handlers);
}

Service* Service::addObjRef(lua_State* L, const std::string& name, rl::Arg index, const std::string& type,
                            rl::Arg handlers)
{
    std::string ind;
    if (lua_type(index.L, index.idx) == LUA_TSTRING)
        ind = lua_tostring(index.L, index.idx);
    else if (lua_type(index.L, index.idx) == LUA_TNUMBER)
    {
        int32_t v = 0;
        if (set_element_raw(index.L, DataTypes_int32_t, &v, index.idx))
            throw InvalidArgumentException("objref index must be an int32 integer or a string");
        ind = std::to_string(v);
    }
    else
        throw InvalidArgumentException("objref index must be an int32 integer or a string");
    return add_child(L, name, ind, type, handlers);
}

void Service::close()
{
    if (closed_)
        return;
    if (!root_)
        throw InvalidOperationException("only the registered service can be closed");
    closed_ = true;
    obj_->handlers->closed.store(true);
    if (!node_->shutdown)
        node_->node->CloseService(name_);
}

// ------------------------------------------------------------------------------------------
// Node functions

std::string register_service_type(const std::shared_ptr<NodeEntry>& node, const std::string& def)
{
    if (node->shutdown)
        throw InvalidOperationException("node has been shut down");
    RR_SHARED_PTR<StubFactory> f = RR_MAKE_SHARED<StubFactory>(def);
    node->node->RegisterServiceType(f);
    return f->GetServiceName();
}

int start_tcp_server(const std::shared_ptr<NodeEntry>& node, int port)
{
    if (node->shutdown)
        throw InvalidOperationException("node has been shut down");
    RR_SHARED_PTR<TcpTransport> tcp = node->tcp;
    if (!tcp)
        throw InvalidOperationException("start the server transports of a node borrowed from the host in the host");
    tcp->StartServer(port);
    return tcp->GetListenPort();
}

Service* register_service(lua_State* L, const std::shared_ptr<NodeEntry>& node, const std::string& name,
                          const std::string& type, rl::Arg handlers)
{
    if (node->shutdown)
        throw InvalidOperationException("node has been shut down");
    RR_SHARED_PTR<LuaServiceObject> obj = new_object(L, node, type, handlers);
    boost::tuple<boost::string_ref, boost::string_ref> parts = SplitQualifiedName(type);
    node->node->RegisterService(name, parts.get<0>().to_string(), obj);
    StateContext::require(L)->track_service(node, name);
    return new Service(node, name, obj, true);
}

} // namespace rl
