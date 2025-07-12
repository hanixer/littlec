int main() {
	int x = 1;
	int* p = &x;
	int** q = &p;
	**q = *p + 1;
	return x;
}
