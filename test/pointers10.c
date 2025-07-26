int foo(int x, int y) {
	return x - y;
}

int main() {
	int x = 100;
	int y = 200;
	int* p = &x;
	int* q = &y;
	return foo(*p, *q);
}

