int test(int a, int b) {
	return a < b;
}

int main() {
	if (test(1, 2)) {
		return 1;
	}
	return 123;
}
