int main() {
    int a = 0;
    int c = 0;
    do {
        a++;
        int b = 0;
        while (b < 10) {
            if (b == 5) {
                break;
            }
            b++;
        }
        c += b;
    } while (a < 10);
    return a + c;
}