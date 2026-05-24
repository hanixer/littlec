#include "ir.h"

u32 getSizeFromType(Type* type) {
	u32 size;
	switch (type->kind) {
	case Type_Char:
		size = 1;
		break;
	case Type_Int:
		size = 4;
		break;
	case Type_Int64:
		size = 8;
		break;
	case Type_Pointer:
		size = 8;
		break;
	default:
		size = 8;
		fprintf(stderr, "Cannot get size from type: %d\n", type->kind);
		assert(false);
		break;
	}
	return size;
}

Reg lowerRegSizeIfNeeded(u32 size, Reg regq) {
	Reg result = regq;
	if (size == 1) {
		if (regq == Reg_Rcx) {
			result = Reg_Cl;
		} else if (regq == Reg_Rdx) {
			result = Reg_Dl;
		} else if (regq == Reg_Rax) {
			result = Reg_Al;
		} else if (regq == Reg_R8) {
			result = Reg_R8b;
		} else if (regq == Reg_R9) {
			result = Reg_R9b;
		}
	} else if (size == 4) {
		if (regq == Reg_Rcx) {
			result = Reg_Ecx;
		} else if (regq == Reg_Rdx) {
			result = Reg_Edx;
		} else if (regq == Reg_Rax) {
			result = Reg_Eax;
		} else if (regq == Reg_R8) {
			result = Reg_R8d;
		} else if (regq == Reg_R9) {
			result = Reg_R9d;
		}
	}
	return result;
}

bool isVarOperand(Operand operand) {
	return operand.kind == Operand_Variable
		|| operand.kind == Operand_TemporaryVar;
}

