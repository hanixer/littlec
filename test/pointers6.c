int update(int* ptr, int y) {
	if (ptr != 0) {
		*ptr = *ptr + y;
		return *ptr;
	} else {
		return 0;
	}
}

int main() {
	int x = 1;
	int* p = &x;
	int* q = 0;
	update(p, 2);
	update(q, 3);
	return x;
}
