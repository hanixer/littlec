int main() {
    // Test combination of empty conditions.
    int a1 = 0;
    for (int i = 0; i < 10; i++) {
        a1 += i;
    }
    int i2 = 0;
    int a2 = 0;
    for (; i2 < 100; i2 += 10) {
        a2 += i2;
    }
    int i3 = 0;
    int a3 = 0;
    for (; 0; i3 += 100) {
        a3 += i3;
    }
    int a4 = 0;
    for (int i4 = 0; i4 < 1000; ) {
        a4 += i4;
        i4 += 100;
    }
    return a1 + a2 + a3 + a4;
}
