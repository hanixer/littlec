int main() {
	int a = 0;
	int b = 0;
	if (a) {
		a++;
		if (b) {
			b++;
		} else {
			b--;
		}
	} else {
		a--;
		if (b) {
			b = 123;
		} else {
			b = 456;
		}
	}
	return a + b;
}
