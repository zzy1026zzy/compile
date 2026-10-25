"""按类型和作用域构造程序，独立记录符号表；再注入已知位置的错误。"""
import random


class Program:
    def __init__(self, rng):
        self.rng = rng
        self.lines = []
        self.scopes = [[]]
        self.active = [0]
        self.variables = [[]]
        self.serial = 0
        self.functions = {"int": [], "char": []}

    def emit(self, text):
        self.lines.append(text)

    def enter(self):
        self.scopes.append([])
        self.active.append(len(self.scopes) - 1)
        self.variables.append([])

    def leave(self):
        self.active.pop()
        self.variables.pop()

    def symbol(self, name, output_type, btype=None, array=False):
        scope = self.active[-1]
        self.scopes[scope].append(f"{scope + 1} {name} {output_type}")
        if btype:
            self.variables[-1].append((name, btype, array))

    def fresh(self):
        self.serial += 1
        return f"v{self.serial}"

    def literal(self, typ):
        return str(self.rng.randint(1, 99)) if typ == "int" else self.rng.choice(["'a'", "'b'", "'0'", "'\\n'"])

    def expr(self, typ, depth=3):
        rng = self.rng
        variables = [v for scope in self.variables for v in scope if v[1] == typ]
        choice = rng.randrange(6) if depth else rng.randrange(2)
        if choice == 0:
            return self.literal(typ)
        if choice == 1 and variables:
            name, _, array = rng.choice(variables)
            return name + (f"[{rng.randrange(2)}]" if array else "")
        if choice == 2 and self.functions[typ]:
            return rng.choice(self.functions[typ]) + "(" + self.expr(typ, depth - 1) + ")"
        if choice == 3:
            other = "char" if typ == "int" else "int"
            return f"({typ})({self.expr(other, depth - 1)})"
        if choice == 4:
            return f"(-({self.expr(typ, depth - 1)}))"
        if choice == 5:
            op = rng.choice(["+", "-", "*", "/", "%"])
            left = self.expr(typ, depth - 1)
            # 除数固定为非零常量，生成过程不依赖被测程序的表达式判断
            right = self.literal(typ) if op in ("/", "%") else self.expr(typ, depth - 1)
            if op in ("/", "%") and typ == "char":
                right = "'b'"
            return f"({left}{op}{right})"
        return self.literal(typ)

    def declaration(self):
        typ = self.rng.choice(["int", "char"])
        array = self.rng.choice([False, True])
        storage = self.rng.choice(["", "const ", "static "])
        name = self.fresh()
        value = self.literal(typ)
        init = "{" + value + "," + self.literal(typ) + "}" if array else value
        self.emit(f"{storage}{typ} {name}{'[2]' if array else ''}={init};")
        label = {"": "", "const ": "Const", "static ": "Static"}[storage]
        self.symbol(name, label + typ.title() + ("Array" if array else ""), typ, array)

    def block(self, depth):
        self.emit("{")
        self.enter()
        for _ in range(self.rng.randint(0, 3)):
            self.declaration()
        self.statements(depth)
        self.leave()
        self.emit("}")

    def statements(self, depth):
        for _ in range(self.rng.randint(2, 6)):
            kind = self.rng.randrange(8 if depth else 5)
            if kind == 0:
                self.emit(f"x={self.expr('int')};")
            elif kind == 1:
                self.emit(f"c={self.expr('char')};")
            elif kind == 2:
                self.emit(f"printf(\"%d%c\",{self.expr('int')},{self.expr('char')});")
            elif kind == 3:
                self.emit(f"if({self.expr('int')}<={self.expr('int')}) ; else ;")
            elif kind == 4:
                self.emit(f"{self.expr(self.rng.choice(['int', 'char']))};")
            elif kind == 5:
                self.block(depth - 1)
            elif kind == 6:
                self.emit("while(0)")
                self.emit("{")
                self.enter()
                self.declaration()
                self.emit("switch(x){case 1: continue; default: break;}")
                self.statements(depth - 1)
                self.emit("break;")
                self.leave()
                self.emit("}")
            else:
                typ = self.rng.choice(["int", "char"])
                self.emit(f"switch({self.expr(typ)}){{")
                self.emit(f"case {self.literal(typ)}:")
                self.block(depth - 1)
                self.emit("break; default: break;}")

    def build(self):
        self.emit("const int G=2;")
        self.symbol("G", "ConstInt", "int")
        for typ, name in [("int", "idI"), ("char", "idC")]:
            self.emit(f"{typ} {name}({typ} p){{return p;}}")
            self.symbol(name, typ.title() + "Func")
            self.enter()
            self.symbol("p", typ.title(), typ)
            self.leave()
            self.functions[typ].append(name)
        for _ in range(self.rng.randint(0, 3)):
            typ = self.rng.choice(["int", "char"])
            name = "fun" + self.fresh()
            self.emit(f"{typ} {name}({typ} p){{return p;}}")
            self.symbol(name, typ.title() + "Func")
            self.enter()
            self.symbol("p", typ.title(), typ)
            self.leave()
            self.functions[typ].append(name)
        self.emit("int main(){")
        self.enter()
        for name, typ, label, declaration in [
            ("x", "int", "Int", "int x=1;"),
            ("c", "char", "Char", "char c='a';"),
            ("a", "int", "IntArray", "int a[2]={1,2};"),
            ("k", "int", "ConstInt", "const int k=2;")]:
            self.emit(declaration)
            self.symbol(name, label, typ, name == "a")
        for _ in range(self.rng.randint(0, 5)):
            self.declaration()
        self.statements(self.rng.randint(1, 3))
        self.emit("return 0;")
        self.emit("}")
        self.leave()
        return "\n".join(self.lines) + "\n", "\n".join(s for scope in self.scopes for s in scope) + "\n"


def generate(rounds, seed):
    rng = random.Random(seed)
    # 每轮包含一份正确程序和一份由它派生的错误程序
    mutations = [
        ("int x;", 'b'), ("unknown=1;", 'c'), ("idI();", 'd'),
        ("idI(c);", 'e'), ("x=c;", 'e'), ("x=a[c];", 'e'),
        ("k=3;", 'h'), ('printf("%d");', 'l'), ("break;", 'm'),
        ("continue;", 'm'), ("switch(1){case 0:; case 0:;}", 'n'),
        ("switch(1){default:; default:;}", 'n'),
        ("idI(1)", 'i'), ("if(1 {;}", 'j'),
    ]
    for number in range(rounds):
        program = Program(rng)
        source, expected = program.build()
        yield f"random_valid_{number:05d}", source, expected, "symbol"
        lines = source.splitlines()
        position = len(lines) - 2
        injected = rng.sample(mutations, rng.randint(1, 6))
        errors = "".join(f"{position + offset + 1} {code}\n"
                         for offset, (_, code) in enumerate(injected))
        lines[position:position] = [text for text, _ in injected]
        yield f"random_error_{number:05d}", "\n".join(lines) + "\n", errors, "error"
