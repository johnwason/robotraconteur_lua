// Copyright 2026 the robotraconteur_lua authors. SPDX-License-Identifier: Apache-2.0
//
// JSON encoding of values (RR core's JsonCodec). A value is packed as the given type with the
// marshaller, exactly as for a property, and the packed element is encoded; decoding is the
// reverse. Named types resolve through the service types registered with the node, and those pulled
// by the client of the client option.
#include "rrlua/node.hpp"

#include "rrlua/client.hpp"

#include "rrlua/marshal.hpp"

#include <RobotRaconteur/Json.h>

namespace rl
{

namespace
{

RR_SHARED_PTR<RobotRaconteur::TypeDefinition> json_value_type(const std::string& type)
{
    RR_SHARED_PTR<RobotRaconteur::TypeDefinition> t = RR_MAKE_SHARED<RobotRaconteur::TypeDefinition>();
    t->FromString(type + " value");
    return t;
}

// options[name], if it is present. Raw access only.
bool json_option(lua_State* L, int idx, const char* name, int expected_type)
{
    lua_checkstack(L, 1);
    lua_pushstring(L, name);
    lua_rawget(L, idx);
    if (lua_isnil(L, -1))
    {
        lua_pop(L, 1);
        return false;
    }
    if (lua_type(L, -1) != expected_type)
    {
        lua_pop(L, 1);
        throw RobotRaconteur::InvalidArgumentException(std::string("JSON option ") + name + " must be a " +
                                                       lua_typename(L, expected_type));
    }
    return true;
}

int32_t json_int_option(lua_State* L, int idx, const char* name)
{
    int isnum = 0;
    lua_Number v = lua_tonumberx(L, -1, &isnum);
    lua_pop(L, 1);
    if (!isnum || v != static_cast<lua_Number>(static_cast<int32_t>(v)))
        throw RobotRaconteur::InvalidArgumentException(std::string("JSON option ") + name + " must be an integer");
    (void)idx;
    return static_cast<int32_t>(v);
}

bool json_bool_option(lua_State* L)
{
    bool v = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    return v;
}

// {client = c, indent = n, useBase64 = b, base64ArrayLengthThreshold = n, embedServiceDefinitions = b}.
// With client, the service definitions it pulled are added to the codec and to ctx.
RobotRaconteur::JsonCodec json_codec(const RR_SHARED_PTR<RobotRaconteur::RobotRaconteurNode>& node,
                                     const rl::Arg* options, MarshalContext& ctx)
{
    RobotRaconteur::JsonCodec codec(node);
    ctx.node = node;
    if (!options || options->L == nullptr || lua_isnoneornil(options->L, options->idx))
        return codec;
    lua_State* L = options->L;
    int idx = options->idx;
    if (!lua_istable(L, idx))
        throw RobotRaconteur::InvalidArgumentException("JSON options must be a table");
    if (json_option(L, idx, "indent", LUA_TNUMBER))
        codec.SetIndent(json_int_option(L, idx, "indent"));
    if (json_option(L, idx, "useBase64", LUA_TBOOLEAN))
        codec.SetUseBase64(json_bool_option(L));
    if (json_option(L, idx, "base64ArrayLengthThreshold", LUA_TNUMBER))
        codec.SetBase64ArrayLengthThreshold(json_int_option(L, idx, "base64ArrayLengthThreshold"));
    if (json_option(L, idx, "embedServiceDefinitions", LUA_TBOOLEAN))
        codec.SetEmbedServiceDefinitions(json_bool_option(L));
    if (json_option(L, idx, "client", LUA_TUSERDATA))
    {
        Client* c = client_from_lua ? client_from_lua(L, -1) : nullptr;
        lua_pop(L, 1);
        if (!c)
            throw RobotRaconteur::InvalidArgumentException("JSON option client must be a robotraconteur client");
        RR_SHARED_PTR<DynamicStub> stub = c->connected_stub();
        if (stub->RRGetNode() != node)
            throw RobotRaconteur::InvalidArgumentException("JSON option client belongs to another node");
        std::vector<std::string> names = node->GetPulledServiceTypes(stub);
        for (std::vector<std::string>::const_iterator it = names.begin(); it != names.end(); ++it)
            codec.AddServiceDefinition(node->GetPulledServiceType(stub, *it)->ServiceDef());
        ctx = stub->marshal_context();
    }
    return codec;
}

std::string json_encode(Node& n, lua_State* L, const rl::Arg& value, const std::string& type,
                        const rl::Arg* options, bool document)
{
    MarshalContext ctx;
    RobotRaconteur::JsonCodec codec = json_codec(n.rr_node(), options, ctx);
    RR_INTRUSIVE_PTR<RobotRaconteur::MessageElement> el = pack_element(L, value.idx, json_value_type(type), ctx);
    return document ? codec.EncodeDocument(el, type) : codec.EncodeValue(el, type);
}

rl::Ret json_decode(Node& n, lua_State* L, const std::string& json, const std::string& type, const rl::Arg* options)
{
    MarshalContext ctx;
    RobotRaconteur::JsonCodec codec = json_codec(n.rr_node(), options, ctx);
    RR_INTRUSIVE_PTR<RobotRaconteur::MessageElement> el = codec.DecodeValue(json, type);
    unpack_element(L, el, json_value_type(type), ctx);
    return {1};
}

rl::Ret json_decode_document(Node& n, lua_State* L, const std::string& json, const rl::Arg* options)
{
    MarshalContext ctx;
    RobotRaconteur::JsonCodec codec = json_codec(n.rr_node(), options, ctx);
    std::string type;
    RR_INTRUSIVE_PTR<RobotRaconteur::MessageElement> el = codec.DecodeDocument(json, type);
    if (!lua_checkstack(L, 2))
        throw RobotRaconteur::InternalErrorException("Lua stack overflow");
    unpack_element(L, el, json_value_type(type), ctx);
    lua_pushlstring(L, type.data(), type.size());
    return {2};
}

} // namespace

std::string Node::jsonEncode(lua_State* L, rl::Arg value, const std::string& type)
{
    return json_encode(*this, L, value, type, nullptr, false);
}

std::string Node::jsonEncode(lua_State* L, rl::Arg value, const std::string& type, rl::Arg options)
{
    return json_encode(*this, L, value, type, &options, false);
}

std::string Node::jsonEncodeDocument(lua_State* L, rl::Arg value, const std::string& type)
{
    return json_encode(*this, L, value, type, nullptr, true);
}

std::string Node::jsonEncodeDocument(lua_State* L, rl::Arg value, const std::string& type, rl::Arg options)
{
    return json_encode(*this, L, value, type, &options, true);
}

rl::Ret Node::jsonDecode(lua_State* L, const std::string& json, const std::string& type)
{
    return json_decode(*this, L, json, type, nullptr);
}

rl::Ret Node::jsonDecode(lua_State* L, const std::string& json, const std::string& type, rl::Arg options)
{
    return json_decode(*this, L, json, type, &options);
}

rl::Ret Node::jsonDecodeDocument(lua_State* L, const std::string& json)
{
    return json_decode_document(*this, L, json, nullptr);
}

rl::Ret Node::jsonDecodeDocument(lua_State* L, const std::string& json, rl::Arg options)
{
    return json_decode_document(*this, L, json, &options);
}

} // namespace rl
