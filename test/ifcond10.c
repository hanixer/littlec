int main() {
    int a = 0;
    int b = 1;
    int c = 2;
    int d = 3;
    if ((a || b) && (c || d)) {
        a = 1;
    } else {
        a = 2;
    }
    int a2 = 0;
    int b2 = 1;
    int c2 = 2;
    int d2 = 3;
    int e2 = 4;
    int f2 = 5;
    if ((a2 || b2) && (c2 || d2) && (e2 || f2)) {
        a2 = 10;
    } else {
        a2 = 20;
    }
    return a;
}