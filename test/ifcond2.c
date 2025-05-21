int main() {
    int a = 5;
    int b = 10;
    int c = 0;

    // Complex condition with && and comparison
    if (a > 0 && b < 20) {
        c = 1;
    }

    // Complex condition with || and multiple comparisons
    if (a < 0 || (b >= 10 && a == 5)) {
        c = c + 2;
    }

    // Nested conditions with mixed operators
    if (!(a < b) || (b > 15 && c != 0)) {
        c = c + 4;
    }

    return c;
} 