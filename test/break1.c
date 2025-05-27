int main() {
    int a = 0;
    while (a < 10) {
        if (a == 5) {
            a = 1234;
            break;
        }
        ++a;
    }
    int a2 = 1000000;
    while (a2 < 10000000) {
        break;
        a2 += 1;
    }
    return a + a2;
}
