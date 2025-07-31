int main() {
	int a[4];
	int* p = a;
	for (int i = 0; i < 4; i++)  {
		p[i] = i + 1;
	}
	int sum = 0;
	for (int i = 0; i < 4; i++) {
		sum += a[i];
	}
	return sum;
}
