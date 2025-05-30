int main() {
    int a = 0;
    for (int i = 0; i < 10 && a != 5; i++) {
        a += i;
    }
    return a;
}