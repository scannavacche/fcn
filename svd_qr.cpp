#include "svd_qr.h"

#include <algorithm>
#include <cstdio>
#include <iostream>
#include "alglib/linalg.h"

using namespace alglib;

namespace {

void set_identity(real_2d_array &A, int n)
{
    A.setlength(n, n);

    for(int i = 0; i < n; i++)
        for(int j = 0; j < n; j++)
            A[i][j] = (i == j ? 1.0 : 0.0);
}


void extract_bidiag(const real_2d_array& B,
                    real_1d_array& D,
                    real_1d_array& E,
                    bool isupper = true)
{
    int m = B.rows();
    int n = B.cols();

    int p = std::min(m, n);

    D.setlength(p);

    if(p > 1)
        E.setlength(p - 1);
    else
        E.setlength(0);

    // -------------------------
    // diagonale principale
    // -------------------------
    for(int i = 0; i < p; i++)
        D[i] = B[i][i];

    // -------------------------
    // upper bidiagonal
    // -------------------------
    if(isupper)
    {
        for(int i = 0; i < p - 1; i++)
            E[i] = B[i][i + 1];
    }
    else
    {
        // lower bidiagonal
        for(int i = 0; i < p - 1; i++)
            E[i] = B[i + 1][i];
    }
}

real_2d_array to_alglib(const Mat& A, bool verbose)
{
    if (verbose) printf("to alglib: inizio \n");

    int m = A.size();
    if (verbose) printf("to alglib: m = %d\n", m);
    int n = A[0].size();
    if (verbose) printf("to alglib: n = %d\n", n);

    real_2d_array B;
    B.setlength(m, n);

    for(int i = 0; i < m; i++)
        for(int j = 0; j < n; j++)
            B[i][j] = A[i][j];

    return B;
}

Mat from_alglib(const real_2d_array& A)
{
    int m = A.rows();
    int n = A.cols();

    Mat B(m, Vec(n));

    for(int i = 0; i < m; i++)
        for(int j = 0; j < n; j++)
            B[i][j] = A[i][j];

    return B;
}

Vec from_alglib(const real_1d_array& A)
{
    int n = A.length();

    Vec v(n);
    for(int i = 0; i < n; i++)
        v[i] = A[i];

    return v;
}

} // namespace

int svd_bidiagonale(const Mat& B_in, Mat& Ub, Mat& VTb, Vec& sigma,
                    bool verbose){

    real_2d_array B;
    if (verbose) printf("svd_bidiagonale: inizio\n");
    B = to_alglib(B_in, verbose);
    if (verbose) printf("svd_bidiagonale: B convertita\n");

    ae_int_t n = B.cols(); //colonne
    ae_int_t m = B.rows(); //righe

    bool isupper = true;

    if (m<n) isupper = false;

    int p = std::min(m, n);

    // -------------------------
    // bidiagonale (d, e)
    // -------------------------
    real_1d_array d, e;
    d.setlength(p);
    e.setlength(p-1);

    if (verbose) printf("svd_bidiagonale: estrai diagonali da B \n");

    extract_bidiag(B, d, e, isupper);
    
    // -------------------------
    // output
    // -------------------------
    real_2d_array U, VT, C;
    C.setlength(p,p);

    set_identity(U, m);
    set_identity(VT, n);

    ae_int_t nru = m;
    ae_int_t ncvt = n;
    ae_int_t ncc = 0;

    bool ok = rmatrixbdsvd(
        d, e,
        p,
        isupper,   // upper bidiagonal
        true,      // high accuracy
        U, nru,
        C, ncc,
        VT, ncvt
    );

    if(!ok)
    {
        std::cout << "SVD failed\n";
        return 1;
    }

    Ub = from_alglib(U);
    VTb = from_alglib(VT);
    sigma = from_alglib(d);

    return 0;
}

int svd_valori_singolari(
    const Mat& A,
    Vec& sigma,
    bool verbose)
{
    real_2d_array B = to_alglib(A, verbose);
    real_2d_array U, VT;
    real_1d_array w;

    bool ok = rmatrixsvd(
        B,
        B.rows(),
        B.cols(),
        0,          // U non richiesta
        0,          // VT non richiesta
        2,          // privilegia prestazioni
        w,
        U,
        VT
    );

    if (!ok)
    {
        sigma.clear();
        return 1;
    }

    sigma = from_alglib(w);

    return 0;
}