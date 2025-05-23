int main() {
    int a1 = 0;
    int b1 = 1;
    int c1 = 2;
    int d1 = 3;
    // T || T
    if ((a1 && b1) || (c1 && d1)) {
        a1 = 1;
    } else {
        a1 = 2;
    }
    // F || T
    int a2 = 0;
    int b2 = 1;
    int c2 = 2;
    int d2 = 3;
    if ((a2 && b2) || (c2 && d2)) {
        a2 = 10;
    } else {
        a2 = 2;
    }
    // T || F
    int a3 = 1;
    int b3 = 1;
    int c3 = 0;
    int d3 = 0;
    if ((a3 && b3) || (c3 && d3)) {
        a3 = 100;
    } else {
        a3 = 200;
    }
    //  F || F
    int a4 = 0;
    int b4 = 0;
    int c4 = 0;
    int d4 = 0;
    if ((a4 && b4) || (c4 && d4)) {
        a4 = 1000;
    } else {
        a4 = 2000;
    }
    return a1 + a2 + a3 + a4;
}