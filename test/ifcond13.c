int main() {
    int a = 0;
    int b = 1;
    if (!(a && b)) {
        a = 1;
    } else {
        a = 2;
    }
    int a1 = 1;
    int b1 = 2;
    int c1 = 0;
    if (!(a1 && b1 && c1)) {
        a1 = 10;
    } else {
        a1 = 20;
    }
    int a2 = 0;
    int b2 = 0;
    int c2 = 3;
    int d2 = 4;
    if (!(a2 || b2) && (c2 || d2)) {
        a2 = 100;
    } else {
        a2 = 200;
    }
    int a3 = 0;
    int b3 = 0;
    int c3 = 1;
    int d3 = 0;
    if (!((a3 || b3) && (c3 || d3))) {
        a3 = 1000;
    } else {
        a3 = 2000;
    }
    int a4 = 0;
    int b4 = 0;
    int c4 = 1;
    int d4 = 2;
    if (!(a4 && b4) || (c4 && d4)) {
        a4 = 10000;
    } else {
        a4 = 20000;
    }
    return a + a1 + a2 + a3 + a4;
}