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
		switch (regq) {
			case Reg_Rax:
				result = Reg_Al;
				break;
			case Reg_Rbx:
				result = Reg_Bl;
				break;
			case Reg_Rcx:
				result = Reg_Cl;
				break;
			case Reg_Rdx:
				result = Reg_Dl;
				break;
			case Reg_R8:
				result = Reg_R8b;
				break;
			case Reg_R9:
				result = Reg_R9b;
				break;
			case Reg_R10:
				result = Reg_R10b;
				break;
			case Reg_R11:
				result = Reg_R11b;
				break;
			case Reg_R12:
				result = Reg_R12b;
				break;
			case Reg_R13:
				result = Reg_R13b;
				break;
			case Reg_R14:
				result = Reg_R14b;
				break;
			case Reg_R15:
				result = Reg_R15b;
				break;
			case Reg_Rsi:
				result = Reg_Sil;
				break;
			case Reg_Rdi:
				result = Reg_Dil;
				break;
			case Reg_Rsp:
				result = Reg_Spl;
				break;
			case Reg_Rbp:
				result = Reg_Bpl;
				break;
			default:
				break;
		}
	} else if (size == 4) {
		switch (regq) {
			case Reg_Rax:
				result = Reg_Eax;
				break;
			case Reg_Rbx:
				result = Reg_Ebx;
				break;
			case Reg_Rcx:
				result = Reg_Ecx;
				break;
			case Reg_Rdx:
				result = Reg_Edx;
				break;
			case Reg_R8:
				result = Reg_R8d;
				break;
			case Reg_R9:
				result = Reg_R9d;
				break;
			case Reg_R10:
				result = Reg_R10d;
				break;
			case Reg_R11:
				result = Reg_R11d;
				break;
			case Reg_R12:
				result = Reg_R12d;
				break;
			case Reg_R13:
				result = Reg_R13d;
				break;
			case Reg_R14:
				result = Reg_R14d;
				break;
			case Reg_R15:
				result = Reg_R15d;
				break;
			case Reg_Rsi:
				result = Reg_Esi;
				break;
			case Reg_Rdi:
				result = Reg_Edi;
				break;
			case Reg_Rsp:
				result = Reg_Esp;
				break;
			case Reg_Rbp:
				result = Reg_Ebp;
				break;
			default:
				break;
		}
	}
	return result;
}

bool isVarOperand(Operand operand) {
	return operand.kind == Operand_Variable
		|| operand.kind == Operand_TemporaryVar;
}

char* getRegString(Reg reg) {
	switch (reg) {
		case Reg_Rax:
			return "rax";
		case Reg_Eax:
			return "eax";
		case Reg_Al:
			return "al";
		case Reg_Ah:
			return "ah";
		case Reg_Ax:
			return "ax";
		case Reg_Rbx:
			return "rbx";
		case Reg_Ebx:
			return "ebx";
		case Reg_Bx:
			return "bx";
		case Reg_Bh:
			return "bh";
		case Reg_Bl:
			return "bl";
		case Reg_Rcx:
			return "rcx";
		case Reg_Ecx:
			return "ecx";
		case Reg_Cl:
			return "cl";
		case Reg_Ch:
			return "ch";
		case Reg_Cx:
			return "cx";
		case Reg_Rdx:
			return "rdx";
		case Reg_Edx:
			return "edx";
		case Reg_Dl:
			return "dl";
		case Reg_Dh:
			return "dh";
		case Reg_Dx:
			return "dx";
		case Reg_R8:
			return "r8";
		case Reg_R8d:
			return "r8d";
		case Reg_R8b:
			return "r8b";
		case Reg_R8w:
			return "r8w";
		case Reg_R9:
			return "r9";
		case Reg_R9d:
			return "r9d";
		case Reg_R9b:
			return "r9b";
		case Reg_R9w:
			return "r9w";
		case Reg_R10:
			return "r10";
		case Reg_R10d:
			return "r10d";
		case Reg_R10w:
			return "r10w";
		case Reg_R10b:
			return "r10b";
		case Reg_R11:
			return "r11";
		case Reg_R11d:
			return "r11d";
		case Reg_R11w:
			return "r11w";
		case Reg_R11b:
			return "r11b";
		case Reg_R12:
			return "r12";
		case Reg_R12d:
			return "r12d";
		case Reg_R12w:
			return "r12w";
		case Reg_R12b:
			return "r12b";
		case Reg_R13:
			return "r13";
		case Reg_R13d:
			return "r13d";
		case Reg_R13w:
			return "r13w";
		case Reg_R13b:
			return "r13b";
		case Reg_R14:
			return "r14";
		case Reg_R14d:
			return "r14d";
		case Reg_R14w:
			return "r14w";
		case Reg_R14b:
			return "r14b";
		case Reg_R15:
			return "r15";
		case Reg_R15d:
			return "r15d";
		case Reg_R15w:
			return "r15w";
		case Reg_R15b:
			return "r15b";
		case Reg_Rsp:
			return "rsp";
		case Reg_Esp:
			return "esp";
		case Reg_Sp:
			return "sp";
		case Reg_Spl:
			return "spl";
		case Reg_Rsi:
			return "rsi";
		case Reg_Esi:
			return "esi";
		case Reg_Si:
			return "si";
		case Reg_Sil:
			return "sil";
		case Reg_Rdi:
			return "rdi";
		case Reg_Edi:
			return "edi";
		case Reg_Di:
			return "di";
		case Reg_Dil:
			return "dil";
		case Reg_Rbp:
			return "rbp";
		case Reg_Ebp:
			return "ebp";
		case Reg_Bp:
			return "bp";
		case Reg_Bpl:
			return "bpl";
		default:
			fprintf(stderr, "Cannot get string for reg %d\n", reg);
			assert(false);
			return "wrongReg";
	}
}

