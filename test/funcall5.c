int func4l(int a, int b, int c, int d) {
	return a + b + c + d;
}

int func6l(int a, int b, int c, int d, int e, int f) {
	return a + b + c + d + e + f;
}

int func5t(int a, int b, int c, int d, int e) {
	return func4l(a, b, c, d) + func6l(a, b, c, d, a, a);
}

int main() {
	return func5t(1, 2, 3, 4, 5);
}

