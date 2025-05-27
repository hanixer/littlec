int main() {
    int a = 0;
    int b = 0;
    while (a < 10) {
        a++;
        if (a < 5) {
            continue;
        }
        b++;
    }
    return b;
}