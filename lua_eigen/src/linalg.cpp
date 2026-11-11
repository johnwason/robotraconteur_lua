// Copyright 2026 the robotraconteur_lua authors. SPDX-License-Identifier: Apache-2.0
//
// Linear algebra (M1.2): transpose, dot, cross, norm, solve (QR, LDLT), inverse,
// determinant, pseudoinverse, SVD, symmetric eigendecomposition.
//
// Same discipline as matrix.cpp: check, allocate outputs, then compute with no Lua calls.
// Decomposition objects live only inside le_compute's lambda; any failure is reported
// through a status value and raised after the lambda (and the decomposition) are gone.

#include "internal.hpp"

#include <Eigen/Cholesky>
#include <Eigen/Dense>
#include <Eigen/Eigenvalues>
#include <Eigen/QR>
#include <Eigen/SVD>

#include <cstring>
#include <limits>

namespace le
{
namespace
{
using namespace detail;

void require_square(lua_State* L, const MatrixHeader* m, const char* op)
{
    if (m->rows != m->cols)
        luaL_error(L, "lua_eigen: %s: matrix must be square (got %dx%d)", op, (int)m->rows,
                   (int)m->cols);
}

void require_vector(lua_State* L, const MatrixHeader* m, const char* op)
{
    if (!is_vector(m))
        luaL_error(L, "lua_eigen: %s: expected a vector (got %dx%d)", op, (int)m->rows,
                   (int)m->cols);
}

int m_transpose(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    MatrixHeader* out = push_new(L, a->cols, a->rows);
    le_compute(L, [&] { map(out) = map(a).transpose(); });
    return 1;
}

// a:dot(b) for two vectors of the same length (either orientation).
int m_dot(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    MatrixHeader* b = check(L, 2);
    require_vector(L, a, "dot");
    require_vector(L, b, "dot");
    if (numel(a) != numel(b))
        return luaL_error(L, "lua_eigen: dot: length mismatch (%d and %d)", (int)numel(a),
                          (int)numel(b));
    double r = 0;
    for (std::int64_t k = 0; k < numel(a); ++k)
        r += data(a)[k] * data(b)[k];
    lua_pushnumber(L, r);
    return 1;
}

// a:cross(b) for two 3-vectors; the result has a's shape.
int m_cross(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    MatrixHeader* b = check(L, 2);
    if (!is_vector(a) || !is_vector(b) || numel(a) != 3 || numel(b) != 3)
        return luaL_error(L, "lua_eigen: cross: expected two 3-vectors");
    MatrixHeader* out = push_new(L, a->rows, a->cols);
    const double* x = data(a);
    const double* y = data(b);
    double* z = data(out);
    z[0] = x[1] * y[2] - x[2] * y[1];
    z[1] = x[2] * y[0] - x[0] * y[2];
    z[2] = x[0] * y[1] - x[1] * y[0];
    return 1;
}

// m:norm(): Frobenius norm (the 2-norm for vectors).
int m_norm(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    double r = 0;
    le_compute(L, [&] { r = map(a).norm(); });
    lua_pushnumber(L, r);
    return 1;
}

int m_det(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    require_square(L, a, "det");
    double r = 1;
    if (a->rows > 0)
        le_compute(L, [&] { r = map(a).partialPivLu().determinant(); });
    lua_pushnumber(L, r);
    return 1;
}

int m_inverse(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    require_square(L, a, "inverse");
    MatrixHeader* out = push_new(L, a->rows, a->cols);
    bool ok = true;
    le_compute(L, [&] {
        Eigen::FullPivLU<Eigen::MatrixXd> lu(map(a));
        ok = lu.isInvertible();
        if (ok)
            map(out) = lu.inverse();
    });
    if (!ok)
        return luaL_error(L, "lua_eigen: inverse: matrix is singular");
    return 1;
}

// la.solve(A, b [, method]): least-squares/exact solution of A x = b.
//   "qr" (default): column-pivoting Householder QR; any shape, rank-revealing.
//   "ldlt": robust Cholesky for symmetric positive or negative semidefinite A.
int l_solve(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    MatrixHeader* b = check(L, 2);
    const char* method = luaL_optstring(L, 3, "qr");
    bool use_ldlt;
    if (std::strcmp(method, "qr") == 0)
        use_ldlt = false;
    else if (std::strcmp(method, "ldlt") == 0)
        use_ldlt = true;
    else
        return luaL_argerror(L, 3, "method must be \"qr\" or \"ldlt\"");
    if (a->rows != b->rows)
        return luaL_error(L, "lua_eigen: solve: A has %d rows but b has %d", (int)a->rows,
                          (int)b->rows);
    if (use_ldlt)
        require_square(L, a, "solve (ldlt)");
    MatrixHeader* out = push_new(L, a->cols, b->cols);
    enum
    {
        kOk,
        kRankDeficient,
        kNotSpd
    } status = kOk;
    le_compute(L, [&] {
        if (use_ldlt)
        {
            Eigen::LDLT<Eigen::MatrixXd> ldlt(map(a));
            if (ldlt.info() != Eigen::Success || (!ldlt.isPositive() && !ldlt.isNegative()))
            {
                status = kNotSpd;
                return;
            }
            map(out) = ldlt.solve(map(b));
            if (ldlt.info() != Eigen::Success)
                status = kNotSpd;
        }
        else
        {
            Eigen::ColPivHouseholderQR<Eigen::MatrixXd> qr(map(a));
            if (qr.rank() < std::min(a->rows, a->cols))
            {
                status = kRankDeficient;
                return;
            }
            map(out) = qr.solve(map(b));
        }
    });
    if (status == kRankDeficient)
        return luaL_error(L, "lua_eigen: solve: matrix is rank deficient; use pinv");
    if (status == kNotSpd)
        return luaL_error(L, "lua_eigen: solve: ldlt needs a symmetric semidefinite matrix");
    return 1;
}

// m:pinv([tol]): Moore-Penrose pseudoinverse via SVD. Singular values at or below tol are
// treated as zero; the default is eps * max(rows, cols) * largest singular value.
int m_pinv(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    bool has_tol = !lua_isnoneornil(L, 2);
    double tol = has_tol ? luaL_checknumber(L, 2) : 0.0;
    if (has_tol && !(tol >= 0))
        return luaL_argerror(L, 2, "tolerance must be non-negative");
    MatrixHeader* out = push_new(L, a->cols, a->rows);
    le_compute(L, [&] {
        if (numel(a) == 0)
            return;
        Eigen::BDCSVD<Eigen::MatrixXd> svd(map(a), Eigen::ComputeThinU | Eigen::ComputeThinV);
        const Eigen::VectorXd& s = svd.singularValues();
        double t = has_tol ? tol
                           : std::numeric_limits<double>::epsilon() *
                                 static_cast<double>(std::max(a->rows, a->cols)) *
                                 (s.size() ? s(0) : 0.0);
        Eigen::VectorXd sinv = s;
        for (Eigen::Index k = 0; k < s.size(); ++k)
            sinv(k) = s(k) > t ? 1.0 / s(k) : 0.0;
        map(out).noalias() = svd.matrixV() * sinv.asDiagonal() * svd.matrixU().transpose();
    });
    return 1;
}

// m:svd() -> U, S, V with m = U * diag(S) * V^T; thin factors, S descending (column vector).
int m_svd(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    std::int64_t k = std::min(a->rows, a->cols);
    MatrixHeader* u = push_new(L, a->rows, k);
    MatrixHeader* s = push_new(L, k, 1);
    MatrixHeader* v = push_new(L, a->cols, k);
    le_compute(L, [&] {
        if (k == 0)
            return;
        Eigen::BDCSVD<Eigen::MatrixXd> svd(map(a), Eigen::ComputeThinU | Eigen::ComputeThinV);
        map(u) = svd.matrixU();
        map(s) = svd.singularValues();
        map(v) = svd.matrixV();
    });
    return 3;
}

// m:eigSym() -> values (ascending column vector), vectors (columns) for a symmetric matrix.
int m_eigsym(lua_State* L)
{
    MatrixHeader* a = check(L, 1);
    require_square(L, a, "eigSym");
    std::int64_t n = a->rows;
    // Symmetry check before any allocation for the results.
    double asym = 0, scale = 0;
    for (std::int64_t j = 0; j < n; ++j)
        for (std::int64_t i = 0; i < n; ++i)
        {
            double x = data(a)[j * n + i];
            double y = data(a)[i * n + j];
            asym = std::max(asym, std::fabs(x - y));
            scale = std::max(scale, std::fabs(x));
        }
    if (asym > 1e-12 * std::max(1.0, scale))
        return luaL_error(L, "lua_eigen: eigSym: matrix is not symmetric");
    MatrixHeader* vals = push_new(L, n, 1);
    MatrixHeader* vecs = push_new(L, n, n);
    bool ok = true;
    le_compute(L, [&] {
        if (n == 0)
            return;
        Eigen::SelfAdjointEigenSolver<Eigen::MatrixXd> es(map(a));
        ok = es.info() == Eigen::Success;
        if (ok)
        {
            map(vals) = es.eigenvalues();
            map(vecs) = es.eigenvectors();
        }
    });
    if (!ok)
        return luaL_error(L, "lua_eigen: eigSym: did not converge");
    return 2;
}

int l_dot(lua_State* L) { return m_dot(L); }
int l_cross(lua_State* L) { return m_cross(L); }

const luaL_Reg kMethods[] = {{"transpose", m_transpose}, {"dot", m_dot},       {"cross", m_cross},
                             {"norm", m_norm},           {"det", m_det},       {"inverse", m_inverse},
                             {"pinv", m_pinv},           {"svd", m_svd},       {"eigSym", m_eigsym},
                             {nullptr, nullptr}};

const luaL_Reg kModule[] = {{"solve", l_solve}, {"dot", l_dot}, {"cross", l_cross}, {nullptr, nullptr}};

} // namespace

namespace detail
{
void register_linalg(lua_State* L, int methods_idx, int module_idx)
{
    set_funcs_at(L, methods_idx, kMethods);
    set_funcs_at(L, module_idx, kModule);
}
} // namespace detail

} // namespace le
