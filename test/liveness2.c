int main() {
	int v = 1;
	int w = 42;
	int x = v; // skip
	x += 7;
	int y = x;
	int z = x;
	z += w;
	int tmp_00 = y;
	int tmp_0 = 0-tmp_00;
	int tmp_1 = z;
	tmp_1 += tmp_0;
	return tmp_1;
}
