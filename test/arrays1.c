int main() {
	int ar[5];
	int i = 1;
	int a = 5;
	ar[0] = 0;
	ar[i] = 1;
	ar[i + 1] = 2;
	ar[3] = a + 1;
	int b = ar[i];
	int c = ar[i + 1];
	int d = ar[3];
	return b + c * 100 + d * 1000 + ar[0] * 10000;
}

