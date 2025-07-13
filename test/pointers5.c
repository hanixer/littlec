int update(int* p1, int* p2, int* p3, int* p4, int* p5, int* p6) {
	*p1 = *p1 + 1;
	*p2 = *p2 + 1;
	*p3 = *p3 + 1;
	*p4 = *p4 + 1;
	*p5 = *p5 + 1;
	*p6 = *p6 + 1;
	return *p1;
}

int main() {
	int x1 = 1;
	int x2 = 2;
	int x3 = 3;
	int x4 = 4;
	int x5 = 5;
	int x6 = 6;
	update(&x1, &x2, &x3, &x4, &x5, &x6);
	return x1 + x2 + x3 + x4 + x5 + x6;
}

