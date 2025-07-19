int main() {
	int x = 0;
	int y = 2;
	int* p = (x < 2 ? &x : &y);
	return *p;
}

