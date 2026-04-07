#ifndef SRC_HPP
#define SRC_HPP

#include "fraction.hpp"

// If you don't need the matrix class, disable it.
// The provided framework suggests toggling via IGNORE_MATRIX.
#define IGNORE_MATRIX 0

#include <vector>
#include <stdexcept>
#include <algorithm>

#if IGNORE_MATRIX
// Matrix class placeholder (not used when IGNORE_MATRIX==0)
class matrix { };
#endif

class resistive_network {
private:
    int n; // number of nodes (interfaces)
    int m; // number of connections

    // Store Laplacian L (n x n) built from conductances g = 1/r
    std::vector<std::vector<fraction>> L;

    // Reduced system A = L[0..n-2][0..n-2] for u_n = 0
    std::vector<std::vector<fraction>> A; // size (n-1) x (n-1)

    // Edge list for power computation: (u, v, g)
    struct Edge { int u, v; fraction g; };
    std::vector<Edge> edges;

    // Solve A x = b with exact fractions using Gaussian elimination
    std::vector<fraction> solve_linear(const std::vector<std::vector<fraction>>& M,
                                       const std::vector<fraction>& b) const {
        int sz = static_cast<int>(M.size());
        if (sz == 0) return {};
        // Build augmented matrix [M | b]
        std::vector<std::vector<fraction>> aug(sz, std::vector<fraction>(sz + 1));
        for (int i = 0; i < sz; ++i) {
            for (int j = 0; j < sz; ++j) aug[i][j] = M[i][j];
            aug[i][sz] = b[i];
        }

        int row = 0;
        for (int col = 0; col < sz && row < sz; ++col) {
            int pivot = -1;
            for (int r = row; r < sz; ++r) {
                if (!(aug[r][col] == fraction(0))) { pivot = r; break; }
            }
            if (pivot == -1) continue; // singular column; should not happen for connected network
            if (pivot != row) std::swap(aug[pivot], aug[row]);

            // Normalize pivot row
            fraction piv = aug[row][col];
            for (int c = col; c <= sz; ++c) aug[row][c] = aug[row][c] / piv;

            // Eliminate other rows
            for (int r = 0; r < sz; ++r) {
                if (r == row) continue;
                fraction factor = aug[r][col];
                if (factor == fraction(0)) continue;
                for (int c = col; c <= sz; ++c) {
                    aug[r][c] = aug[r][c] - factor * aug[row][c];
                }
            }
            ++row;
        }

        // Extract solution
        std::vector<fraction> x(sz, fraction(0));
        for (int i = 0; i < sz; ++i) x[i] = aug[i][sz];
        return x;
    }

public:
    // Constructor builds Laplacian and reduced matrix
    resistive_network(int interface_size_, int connection_size_, int from[], int to[], fraction resistance[]) {
        n = interface_size_;
        m = connection_size_;
        L.assign(n, std::vector<fraction>(n, fraction(0)));
        edges.clear(); edges.reserve(m);

        for (int k = 0; k < m; ++k) {
            int u = from[k] - 1;
            int v = to[k] - 1;
            fraction r = resistance[k];
            fraction g = fraction(1) / r; // conductance
            // Build Laplacian
            L[u][u] = L[u][u] + g;
            L[v][v] = L[v][v] + g;
            L[u][v] = L[u][v] - g;
            L[v][u] = L[v][u] - g;
            edges.push_back({u, v, g});
        }

        // Build reduced A (exclude last node as ground)
        if (n >= 2) {
            A.assign(n - 1, std::vector<fraction>(n - 1, fraction(0)));
            for (int i = 0; i < n - 1; ++i) {
                for (int j = 0; j < n - 1; ++j) {
                    A[i][j] = L[i][j];
                }
            }
        } else {
            A.clear();
        }
    }

    ~resistive_network() = default;

    // Equivalent resistance between interface_id1 and interface_id2 (1-based)
    fraction get_equivalent_resistance(int interface_id1, int interface_id2) {
        int a = interface_id1 - 1;
        int b = interface_id2 - 1;
        if (n == 1) return fraction(0);

        // Build current vector I for nodes 0..n-2 (last node grounded: u_n = 0)
        std::vector<fraction> I(n - 1, fraction(0));
        if (a < n - 1) I[a] = I[a] + fraction(1);
        // Inject -1 at b
        if (b < n - 1) I[b] = I[b] - fraction(1);
        // If b == n-1 (ground), it's implicitly -1 at ground, so no entry in I

        // Solve A * U' = I, where U' are voltages of nodes 0..n-2
        std::vector<fraction> Ured = solve_linear(A, I);

        fraction ua = (a < n - 1 ? Ured[a] : fraction(0));
        fraction ub = (b < n - 1 ? Ured[b] : fraction(0));
        return ua - ub; // With 1A between a and b, V diff equals equivalent resistance
    }

    // Voltage at node id given currents (u_n = 0)
    fraction get_voltage(int id, fraction current[]) {
        int idx = id - 1;
        if (n == 1) return fraction(0);
        std::vector<fraction> I(n - 1, fraction(0));
        for (int i = 0; i < n - 1; ++i) I[i] = current[i];
        // current for node n is ignored because u_n = 0 and that equation is removed
        std::vector<fraction> Ured = solve_linear(A, I);
        return Ured[idx];
    }

    // Total power given node voltages U
    fraction get_power(fraction voltage[]) {
        // P = sum over edges g * (u_i - u_j)^2
        fraction P = fraction(0);
        for (const auto &e : edges) {
            fraction diff = voltage[e.u] - voltage[e.v];
            P = P + e.g * diff * diff;
        }
        return P;
    }
};


#endif // SRC_HPP

