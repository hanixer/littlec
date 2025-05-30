int main() {
    int a = 0;
    for (int i = 0; i < 2; i++) {
        int b = ((i == 0) ? 0 : 1) ? 1 : 10;
        a += b;
    }
    return a;
}