int main() {
	char a = 1;
	char b = a;
	char* p = &b;
	*p = *p + 1;
	char c = *p;
	return c * 10 + a;
}
