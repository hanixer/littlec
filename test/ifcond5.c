int main() {
    int a1 = 0;
    int b1 = 1;
    int c1 = 2;
    int d1 = 3;
    if (a1 < b1 && c1 < d1) {
        a1 = 1;
    } else {
        a1 = 2;
    }

    int a2 = 0;
    int b2 = 1;
    int c2 = 2;
    int d2 = 3;
    if (a2 < b2 && d2 < c2) {
        a2 = 100;
    } else {
        a2 = 200;
    }

    return a1 + a2;
}
