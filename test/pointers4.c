int update(int* p) {
	*p = *p + 1;
	return *p;
}

int main() {
	int x = 123;
	update(&x);
	return x;
}
