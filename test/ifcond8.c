int main() {
    int a1 = 0;
    int b1 = 1;
    int c1 = 2;
    int d1 = 0;
    if ((a1 || b1) && (c1 || d1)) {
        a1 = 1;
    } else {
        a1 = 2;
    }
    int a2 = 0;
    int b2 = 0;
    int c2 = 1;
    int d2 = 0;
    if ((a2 || b2) && (c2 || d2)) {
        a2 = 10;
    } else {
        a2 = 20;
    }
    int a3 = 0;
    int b3 = 0;
    int c3 = 0;
    int d3 = 0;
    if ((a3 || b3) && (c3 || d3)) {
        a3 = 100;
    } else {
        a3 = 200;
    }
    return a1 + a2 + a3;
}
