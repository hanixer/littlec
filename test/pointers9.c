int main() {
	int arr[] = {1, 2, 3, 4};
	int* p = arr;
	p = p + 1;
	int a = *p;
	*p = 3;
	int b = arr[1];
	p = p + a;
	int c = *p;
	return a + b * 10 + c * 100;
}

