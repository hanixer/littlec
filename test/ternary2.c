int main() {
    int a = 0;
    for (int i = 0; i < 5; i++) {
        int b = (i < 2) ?
            (i == 0 ? 1 : 10) :
            (i == 2 ? 100 : 1000);
        a += b;
    }
    return a;
}