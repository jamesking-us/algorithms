// Type inference by unification: give every part of an expression a type variable, write down the
// equations the expression's shape demands between them, and solve the equations one at a time by
// building up a substitution.
#include "algoviz/topic.h"

typedef enum { kVar, kBase, kFun } Kind;

// A type: a variable t0, t1, ..., a base type (int or bool), or a function type left -> right.
typedef struct Type Type;
struct Type {
  Kind kind;
  int number;        // of a variable
  const char *name;  // of a base type
  const Type *left;  // of a function type
  const Type *right;
};

static const Type kIntType = {kBase, 0, "int", NULL, NULL};
static const Type kBoolType = {kBase, 0, "bool", NULL, NULL};
#define kInt (&kIntType)
#define kBool (&kBoolType)

static const Type *variable(int number) {
  Type *ty = AV_NEW(Type, 1);
  *ty = (Type){kVar, number, "", NULL, NULL};
  return ty;
}

static const Type *function(const Type *left, const Type *right) {
  Type *ty = AV_NEW(Type, 1);
  *ty = (Type){kFun, 0, "", left, right};
  return ty;
}

// A type as text; a function type on the left of an arrow gets brackets.
static const char *show(const Type *ty) {
  if (ty->kind == kVar) {
    return av_format("t%d", ty->number);
  }
  if (ty->kind == kBase) {
    return ty->name;
  }
  const char *left = show(ty->left);
  if (ty->left->kind == kFun) {
    left = av_format("(%s)", left);
  }
  return av_format("%s -> %s", left, show(ty->right));
}

// A part of the expression: its node in the picture, what the node says and its type.
typedef struct {
  AvNode *view;
  const char *label;
  const Type *type;
} Part;

typedef AV_VEC(const Type *) Types;
typedef AV_VEC(AvNode *) NodeList;
typedef AV_VEC(Part) Parts;

// The equations collected from an expression and the substitution that solves them so far.
typedef struct {
  AvTracer *t;
  Types left;  // equation k says left[k] = right[k]
  Types right;
  NodeList origin;  // the part of the expression each equation came from
  Types binding;    // binding[v] is what variable v stands for, once known
  Parts parts;      // every part of the expression, in the order they were met
  AvNodes *tree;
  AvGrid *equations;
  AvGrid *substitution;
} Inference;

static void new_inference(Inference *inf, AvTracer *t) {
  *inf = (Inference){0};
  inf->t = t;
  inf->tree = av_nodes(t, "expression", "tree");
  static const char *const no_rows[] = {""};
  const char *equation_columns[] = {"number"};
  inf->equations = av_table(t, "equations", no_rows, 0, equation_columns, 1);
  const char *substitution_columns[] = {"from equation"};
  inf->substitution = av_table(t, "substitution", no_rows, 0, substitution_columns, 1);
}

// A type variable not used before.
static const Type *fresh(Inference *inf) {
  av_push(&inf->binding, NULL);
  return variable(inf->binding.len - 1);
}

// Add the equation left = right to the list.
static void require(Inference *inf, const Type *left, const Type *right, AvNode *origin) {
  av_push(&inf->left, left);
  av_push(&inf->right, right);
  av_push(&inf->origin, origin);
  const int row = av_grid_add_row(inf->equations, av_format("%s = %s", show(left), show(right)));
  av_grid_set(inf->equations, row, 0, row + 1);
}

// A node of the expression tree and the type variable that stands for its type.
static Part node(Inference *inf, const char *label) {
  AvNode *view = av_nodes_create_label(inf->tree, 0, label);
  const Type *ty = fresh(inf);
  av_node_note(view, show(ty));
  av_push(&inf->parts, (Part){view, label, ty});
  return av_last(&inf->parts);
}

// Walk the expression, giving each part a type variable and writing down what its shape demands.
// `names` and `types` are the variables in scope, innermost last. Returns the part's node and type.
static Part generate(Inference *inf, const AvJson *expression, AvStrs *names, Types *types) {
  const char *kind = av_at_str(expression, 0);
  if (strcmp(kind, "int") == 0) {
    const Part part = node(inf, av_format("%lld", av_at_int(expression, 1)));
    require(inf, part.type, kInt, part.view);
    return part;
  }
  if (strcmp(kind, "true") == 0 || strcmp(kind, "false") == 0) {
    const Part part = node(inf, kind);
    require(inf, part.type, kBool, part.view);
    return part;
  }
  if (strcmp(kind, "var") == 0) {
    const char *name = av_at_str(expression, 1);
    const Part part = node(inf, name);
    int position = names->len - 1;
    while (position >= 0 && strcmp(names->items[position], name) != 0) {
      position--;
    }
    if (position < 0) {
      av_fail("%s is not defined", name);
    }
    require(inf, part.type, types->items[position], part.view);
    return part;
  }
  if (strcmp(kind, "fun") == 0) {  // fun x. body
    const Part part = node(inf, av_format("fun %s", av_at_str(expression, 1)));
    const Type *parameter = fresh(inf);
    av_push(names, av_at_str(expression, 1));
    av_push(types, parameter);
    const Part body = generate(inf, av_at(expression, 2), names, types);
    names->len--;
    types->len--;
    av_node_set_child(part.view, "0", body.view);
    require(inf, part.type, function(parameter, body.type), part.view);
    return part;
  }
  if (strcmp(kind, "app") == 0) {  // f x
    const Part part = node(inf, "apply");
    const Part callee = generate(inf, av_at(expression, 1), names, types);
    av_node_set_child(part.view, "0", callee.view);
    const Part argument = generate(inf, av_at(expression, 2), names, types);
    av_node_set_child(part.view, "1", argument.view);
    require(inf, callee.type, function(argument.type, part.type), part.view);
    return part;
  }
  if (strcmp(kind, "add") == 0) {  // a + b
    const Part part = node(inf, "+");
    const Part first = generate(inf, av_at(expression, 1), names, types);
    av_node_set_child(part.view, "0", first.view);
    const Part second = generate(inf, av_at(expression, 2), names, types);
    av_node_set_child(part.view, "1", second.view);
    require(inf, first.type, kInt, part.view);
    require(inf, second.type, kInt, part.view);
    require(inf, part.type, kInt, part.view);
    return part;
  }
  if (strcmp(kind, "if") == 0) {  // if c then a else b
    const Part part = node(inf, "if");
    const Part condition = generate(inf, av_at(expression, 1), names, types);
    av_node_set_child(part.view, "0", condition.view);
    const Part then = generate(inf, av_at(expression, 2), names, types);
    av_node_set_child(part.view, "1", then.view);
    const Part otherwise = generate(inf, av_at(expression, 3), names, types);
    av_node_set_child(part.view, "2", otherwise.view);
    require(inf, condition.type, kBool, part.view);
    require(inf, then.type, otherwise.type, part.view);
    require(inf, part.type, then.type, part.view);
    return part;
  }
  av_fail("unknown kind of expression: %s", kind);
}

// Follow the substitution from a variable to what it stands for, as far as it is known.
static const Type *resolve(const Inference *inf, const Type *ty) {
  while (ty->kind == kVar && inf->binding.items[ty->number] != NULL) {
    ty = inf->binding.items[ty->number];
  }
  return ty;
}

// A type with every solved variable replaced by what it stands for, all the way down.
static const Type *apply_substitution(const Inference *inf, const Type *ty) {
  ty = resolve(inf, ty);
  if (ty->kind == kFun) {
    const Type *left = apply_substitution(inf, ty->left);
    const Type *right = apply_substitution(inf, ty->right);
    return function(left, right);
  }
  return ty;
}

// Whether a variable appears anywhere inside a type, once the substitution is applied.
static bool occurs(const Inference *inf, int var, const Type *ty) {
  ty = resolve(inf, ty);
  if (ty->kind == kVar) {
    return ty->number == var;
  }
  if (ty->kind == kFun) {
    return occurs(inf, var, ty->left) || occurs(inf, var, ty->right);
  }
  return false;
}

// Extend the substitution: from now on the variable stands for the type.
static void bind_variable(Inference *inf, int var, const Type *ty, int equation) {
  inf->binding.items[var] = ty;
  const int row = av_grid_add_row(inf->substitution, av_format("t%d := %s", var, show(ty)));
  av_grid_set(inf->substitution, row, 0, equation + 1);
}

// Unify the two sides of each equation in turn; equations between function types add two more.
// Returns "" when every equation holds, or a description of the first one that cannot.
static const char *solve(Inference *inf) {
  int k = 0;
  while (k < inf->left.len) {
    av_grid_mark(inf->equations, k, 0, "active");
    const Type *left = resolve(inf, inf->left.items[k]);
    const Type *right = resolve(inf, inf->right.items[k]);
    av_set(inf->t, "unify", av_str(av_format("%s with %s", show(left), show(right))));
    const char *problem = "";
    if (left->kind == kVar && right->kind == kVar && left->number == right->number) {
      // the two sides are already the same variable
    } else if (left->kind == kVar) {
      if (occurs(inf, left->number, right)) {
        problem = av_format("%s = %s would make %s contain itself", show(left), show(apply_substitution(inf, right)),
                            show(left));
      } else {
        bind_variable(inf, left->number, right, k);
      }
    } else if (right->kind == kVar) {
      if (occurs(inf, right->number, left)) {
        problem = av_format("%s = %s would make %s contain itself", show(right), show(apply_substitution(inf, left)),
                            show(right));
      } else {
        bind_variable(inf, right->number, left, k);
      }
    } else if (left->kind == kFun && right->kind == kFun) {
      AvNode *origin = inf->origin.items[k];
      require(inf, left->left, right->left, origin);
      require(inf, left->right, right->right, origin);
    } else if (left->kind != right->kind || strcmp(left->name, right->name) != 0) {
      problem = av_format("%s cannot equal %s", show(left), show(right));
    }
    if (problem[0] != '\0') {
      av_grid_mark(inf->equations, k, 0, "rejected");
      av_node_mark(inf->origin.items[k], "rejected");
      return av_format("equation %d cannot hold: %s", k + 1, problem);
    }
    av_grid_mark(inf->equations, k, 0, "visited");
    k++;
  }
  av_set(inf->t, "unify", av_null());
  return "";
}

static void run(const AvJson *input, AvTracer *t) {
  av_legend(t, "rejected", "Cannot hold");
  av_legend(t, "visited", "Solved");
  av_legend(t, "done", "Typed");
  av_notef(t, "Expression: %s", av_get_str(input, "text"));
  Inference inference;
  new_inference(&inference, t);
  AvStrs names = {0};
  Types types = {0};
  const Part whole = generate(&inference, av_get(input, "expression"), &names, &types);
  const char *problem = solve(&inference);
  if (problem[0] != '\0') {
    av_notef(t, "Type error, %s", problem);
    return;
  }
  for (int k = 0; k < inference.parts.len; k++) {
    const Part part = inference.parts.items[k];
    av_node_mark(part.view, "done");
    av_notef(t, "%s = %s, the type of %s", show(part.type), show(apply_substitution(&inference, part.type)),
             part.label);
  }
  av_notef(t, "The expression has type %s", show(apply_substitution(&inference, whole.type)));
}

ALGOVIZ_TOPIC("developer-tools/type-inference", run);
