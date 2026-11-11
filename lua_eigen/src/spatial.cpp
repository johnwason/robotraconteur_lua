// Copyright 2026 the robotraconteur_lua authors. SPDX-License-Identifier: Apache-2.0
//
// Spatial helpers (M1.3): rotations, 4x4 homogeneous transforms, quaternions, roll-pitch-
// yaw and axis-angle.
//
// Conventions (match RR's com.robotraconteur.geometry types and general-robotics-toolbox):
// - Rotation matrices are 3x3 and act on column vectors.
// - Quaternions are 4x1 column vectors [w, x, y, z], unit norm; functions that return one
//   normalize it and choose w >= 0.
// - RPY: R = Rz(yaw) * Ry(pitch) * Rx(roll) (fixed-axis X, then Y, then Z).
// - Axis-angle: angle in radians about a unit axis (the axis is normalized on input).
// - Transforms are 4x4 [R p; 0 0 0 1]; compose them with *.
//
// Fixed-size Eigen types are used only inside the compute lambdas and never cross the
// library boundary (CLAUDE.md, "Eigen").

#include "internal.hpp"

#include <Eigen/Geometry>

#include <cmath>
#include <type_traits>

// These functions keep fixed-size Eigen objects live while calling Lua functions that can
// raise (argument checks, push_new on allocation failure). That is safe only because the
// objects hold no resources: a longjmp past a trivially destructible object leaks nothing.
static_assert(std::is_trivially_destructible<Eigen::Matrix3d>::value, "Matrix3d");
static_assert(std::is_trivially_destructible<Eigen::Matrix4d>::value, "Matrix4d");
static_assert(std::is_trivially_destructible<Eigen::Vector3d>::value, "Vector3d");
static_assert(std::is_trivially_destructible<Eigen::Quaterniond>::value, "Quaterniond");
static_assert(std::is_trivially_destructible<Eigen::AngleAxisd>::value, "AngleAxisd");

namespace le
{
namespace
{
using namespace detail;

constexpr double kRotTol = 1e-6;

void require_shape(lua_State* L, const MatrixHeader* m, std::int64_t r, std::int64_t c,
                   const char* what)
{
    if (m->rows != r || m->cols != c)
        luaL_error(L, "lua_eigen: %s must be %dx%d (got %dx%d)", what, (int)r, (int)c,
                   (int)m->rows, (int)m->cols);
}

void require_vec(lua_State* L, const MatrixHeader* m, std::int64_t n, const char* what)
{
    if (!is_vector(m) || numel(m) != n)
        luaL_error(L, "lua_eigen: %s must be a %d-vector (got %dx%d)", what, (int)n, (int)m->rows,
                   (int)m->cols);
}

Eigen::Matrix3d read3x3(const double* d) { return Eigen::Map<const Eigen::Matrix3d>(d); }

bool is_rotation(const Eigen::Matrix3d& R)
{
    return (R.transpose() * R - Eigen::Matrix3d::Identity()).norm() < kRotTol &&
           std::fabs(R.determinant() - 1.0) < kRotTol;
}

// Check that the matrix at idx is a 3x3 rotation; raises before any C++ object exists.
MatrixHeader* check_rotation(lua_State* L, int idx, const char* what)
{
    MatrixHeader* m = check(L, idx);
    require_shape(L, m, 3, 3, what);
    if (!is_rotation(read3x3(data(m))))
        luaL_error(L, "lua_eigen: %s is not a rotation matrix (orthonormal, det 1)", what);
    return m;
}

MatrixHeader* push_rot(lua_State* L, const Eigen::Matrix3d& R)
{
    MatrixHeader* out = push_new(L, 3, 3);
    Eigen::Map<Eigen::Matrix3d>(data(out)) = R;
    return out;
}

int l_rotx(lua_State* L)
{
    double a = luaL_checknumber(L, 1);
    push_rot(L, Eigen::AngleAxisd(a, Eigen::Vector3d::UnitX()).toRotationMatrix());
    return 1;
}

int l_roty(lua_State* L)
{
    double a = luaL_checknumber(L, 1);
    push_rot(L, Eigen::AngleAxisd(a, Eigen::Vector3d::UnitY()).toRotationMatrix());
    return 1;
}

int l_rotz(lua_State* L)
{
    double a = luaL_checknumber(L, 1);
    push_rot(L, Eigen::AngleAxisd(a, Eigen::Vector3d::UnitZ()).toRotationMatrix());
    return 1;
}

// la.axisAngle(axis, angle) -> R
int l_axis_angle(lua_State* L)
{
    MatrixHeader* k = check(L, 1);
    require_vec(L, k, 3, "axis");
    double angle = luaL_checknumber(L, 2);
    Eigen::Vector3d axis(data(k)[0], data(k)[1], data(k)[2]);
    double n = axis.norm();
    if (!(n > 1e-12))
        return luaL_error(L, "lua_eigen: axisAngle: axis must be non-zero");
    push_rot(L, Eigen::AngleAxisd(angle, axis / n).toRotationMatrix());
    return 1;
}

// la.toAxisAngle(R) -> axis (3x1), angle in [0, pi]. For the identity, axis is [1, 0, 0].
int l_to_axis_angle(lua_State* L)
{
    MatrixHeader* r = check_rotation(L, 1, "R");
    Eigen::AngleAxisd aa(read3x3(data(r)));
    MatrixHeader* out = push_new(L, 3, 1);
    Eigen::Map<Eigen::Vector3d>(data(out)) = aa.axis();
    lua_pushnumber(L, aa.angle());
    return 2;
}

// la.rpy(roll, pitch, yaw) or la.rpy(v) -> R = Rz(yaw) Ry(pitch) Rx(roll)
int l_rpy(lua_State* L)
{
    double r, p, y;
    if (MatrixHeader* v = test(L, 1))
    {
        require_vec(L, v, 3, "rpy");
        r = data(v)[0];
        p = data(v)[1];
        y = data(v)[2];
    }
    else
    {
        r = luaL_checknumber(L, 1);
        p = luaL_checknumber(L, 2);
        y = luaL_checknumber(L, 3);
    }
    push_rot(L, (Eigen::AngleAxisd(y, Eigen::Vector3d::UnitZ()) *
                 Eigen::AngleAxisd(p, Eigen::Vector3d::UnitY()) *
                 Eigen::AngleAxisd(r, Eigen::Vector3d::UnitX()))
                    .toRotationMatrix());
    return 1;
}

// la.toRpy(R) -> roll, pitch, yaw with pitch in [-pi/2, pi/2]. At pitch = +-pi/2 (gimbal
// lock) yaw is set to 0 and roll carries the remaining rotation.
int l_to_rpy(lua_State* L)
{
    MatrixHeader* m = check_rotation(L, 1, "R");
    Eigen::Matrix3d R = read3x3(data(m));
    double r, p, y;
    double c = std::sqrt(R(2, 1) * R(2, 1) + R(2, 2) * R(2, 2));
    p = std::atan2(-R(2, 0), c);
    if (c > 1e-9)
    {
        r = std::atan2(R(2, 1), R(2, 2));
        y = std::atan2(R(1, 0), R(0, 0));
    }
    else
    {
        y = 0;
        r = R(2, 0) < 0 ? std::atan2(R(0, 1), R(1, 1)) : std::atan2(-R(0, 1), R(1, 1));
    }
    lua_pushnumber(L, r);
    lua_pushnumber(L, p);
    lua_pushnumber(L, y);
    return 3;
}

// la.quatToRot(q) -> R. q = [w, x, y, z], normalized on input.
int l_quat_to_rot(lua_State* L)
{
    MatrixHeader* q = check(L, 1);
    require_vec(L, q, 4, "q");
    const double* d = data(q);
    Eigen::Quaterniond qq(d[0], d[1], d[2], d[3]);
    double n = qq.norm();
    if (!(n > 1e-12))
        return luaL_error(L, "lua_eigen: quatToRot: quaternion must be non-zero");
    qq.coeffs() /= n;
    push_rot(L, qq.toRotationMatrix());
    return 1;
}

void push_quat(lua_State* L, Eigen::Quaterniond q)
{
    q.normalize();
    if (q.w() < 0)
        q.coeffs() = -q.coeffs();
    MatrixHeader* out = push_new(L, 4, 1);
    double* d = data(out);
    d[0] = q.w();
    d[1] = q.x();
    d[2] = q.y();
    d[3] = q.z();
}

// la.rotToQuat(R) -> q = [w, x, y, z] with w >= 0.
int l_rot_to_quat(lua_State* L)
{
    MatrixHeader* m = check_rotation(L, 1, "R");
    push_quat(L, Eigen::Quaterniond(read3x3(data(m))));
    return 1;
}

// la.quatMul(a, b) -> a * b (the rotation b followed by a).
int l_quat_mul(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    MatrixHeader* b = check(L, 2);
    require_vec(L, a, 4, "a");
    require_vec(L, b, 4, "b");
    const double* x = data(a);
    const double* y = data(b);
    push_quat(L, Eigen::Quaterniond(x[0], x[1], x[2], x[3]) * Eigen::Quaterniond(y[0], y[1], y[2], y[3]));
    return 1;
}

// la.transform(R, p) -> 4x4 [R p; 0 0 0 1]. R defaults to the identity when nil.
int l_transform(lua_State* L)
{
    Eigen::Matrix3d R = Eigen::Matrix3d::Identity();
    if (!lua_isnil(L, 1))
        R = read3x3(data(check_rotation(L, 1, "R")));
    MatrixHeader* p = check(L, 2);
    require_vec(L, p, 3, "p");
    MatrixHeader* out = push_new(L, 4, 4);
    Eigen::Map<Eigen::Matrix4d> T(data(out));
    T.setIdentity();
    T.topLeftCorner<3, 3>() = R;
    T.topRightCorner<3, 1>() = Eigen::Map<const Eigen::Vector3d>(data(p));
    return 1;
}

MatrixHeader* check_transform(lua_State* L, int idx)
{
    MatrixHeader* m = check(L, idx);
    require_shape(L, m, 4, 4, "T");
    Eigen::Map<const Eigen::Matrix4d> T(data(m));
    if (std::fabs(T(3, 0)) > kRotTol || std::fabs(T(3, 1)) > kRotTol ||
        std::fabs(T(3, 2)) > kRotTol || std::fabs(T(3, 3) - 1.0) > kRotTol)
        luaL_error(L, "lua_eigen: T: last row must be [0 0 0 1]");
    if (!is_rotation(T.topLeftCorner<3, 3>()))
        luaL_error(L, "lua_eigen: T: rotation part is not a rotation matrix");
    return m;
}

// la.transformInverse(T) -> [R^T, -R^T p; 0 0 0 1]
int l_transform_inverse(lua_State* L)
{
    MatrixHeader* m = check_transform(L, 1);
    MatrixHeader* out = push_new(L, 4, 4);
    Eigen::Map<const Eigen::Matrix4d> T(data(m));
    Eigen::Map<Eigen::Matrix4d> Ti(data(out));
    Eigen::Matrix3d Rt = T.topLeftCorner<3, 3>().transpose();
    Ti.setIdentity();
    Ti.topLeftCorner<3, 3>() = Rt;
    Ti.topRightCorner<3, 1>() = -Rt * T.topRightCorner<3, 1>();
    return 1;
}

// la.transformSplit(T) -> R (3x3), p (3x1)
int l_transform_split(lua_State* L)
{
    MatrixHeader* m = check_transform(L, 1);
    Eigen::Map<const Eigen::Matrix4d> T(data(m));
    MatrixHeader* r = push_new(L, 3, 3);
    Eigen::Map<Eigen::Matrix3d>(data(r)) = T.topLeftCorner<3, 3>();
    MatrixHeader* p = push_new(L, 3, 1);
    Eigen::Map<Eigen::Vector3d>(data(p)) = T.topRightCorner<3, 1>();
    return 2;
}

const luaL_Reg kModule[] = {{"rotX", l_rotx},
                            {"rotY", l_roty},
                            {"rotZ", l_rotz},
                            {"axisAngle", l_axis_angle},
                            {"toAxisAngle", l_to_axis_angle},
                            {"rpy", l_rpy},
                            {"toRpy", l_to_rpy},
                            {"quatToRot", l_quat_to_rot},
                            {"rotToQuat", l_rot_to_quat},
                            {"quatMul", l_quat_mul},
                            {"transform", l_transform},
                            {"transformInverse", l_transform_inverse},
                            {"transformSplit", l_transform_split},
                            {nullptr, nullptr}};

} // namespace

namespace detail
{
void register_spatial(lua_State* L, int /*methods_idx*/, int module_idx)
{
    set_funcs_at(L, module_idx, kModule);
}
} // namespace detail

} // namespace le
