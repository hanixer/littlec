int main() {
    int a = 0;
    int b = 1;
    while (a < 10) {
        a = a + b;
        while (b < 100) {
            b = b + 1;
        }
    }
    return a + b;
}