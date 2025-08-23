int main() {
	int ar[] = {1, 2, 3, 4};
	int* p = &ar[1];
	*p = 123;
	return ar[1];
}
