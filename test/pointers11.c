int main() {
	int ar[] = {1, 2, 3, 4};
	int* p = ar + 2;
	int* q = p - 1;
	return *q;
}
