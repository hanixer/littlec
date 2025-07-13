int main() {
	int x = 2;
	int* p = &x;
	int** q = &p;
	int*** r = &q;
	***r = **q * *p;
	return x;
}
