int main() {
	int x = 0;
	int* p = &x;
	*p = 1;
	x = *p + *p;
	return x;
}
