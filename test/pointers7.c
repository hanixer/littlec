// Tests the case where a function returns a pointer.
int* choose1(int* p, int* q) {
	return p;
}

int* choose2(int* p, int* q) {
	return q;
}

int main() {
	int x = 0;
	int y = 0;
	int* p1 = choose1(&x, &y);
	*p1 = 1000;
	int* p2 = choose2(&x, &y);
	*p2 = 10000;
	return x + y;
}

