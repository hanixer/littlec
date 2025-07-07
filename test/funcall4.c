int func2(int a, int b) {
	int c = a;
	c += a;
	c += b;
	return a + b + c;
}

int func6(int a, int b, int c, int d, int e, int f) {
    return func2(a, b) + c + d + e * f;
}

int func5(int a, int b, int c, int d, int e) {
	return a * b * c * d * e;
}

int main() {
    return func6(1, 2, 3, 4, 5, 6) + func5(1, 2, 3, 4, 5);
}

