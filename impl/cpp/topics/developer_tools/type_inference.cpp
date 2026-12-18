// Type inference by unification: give every part of an expression a type variable, write down the
// equations the expression's shape demands between them, and solve the equations one at a time by
// building up a substitution.
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "algoviz/topic.hpp"

using namespace algoviz;

namespace {

enum class Kind { kVar, kBase, kFun };

// A type: a variable t0, t1, ..., a base type (int or bool), or a function type left -> right.
struct Type;
using TypePtr = std::shared_ptr<const Type>;
struct Type {
  Kind kind;
  int number = 0;    // of a variable
  std::string name;  // of a base type
  TypePtr left;      // of a function type
  TypePtr right;
};

const TypePtr kInt = std::make_shared<const Type>(Type{Kind::kBase, 0, "int", nullptr, nullptr});
const TypePtr kBool = std::make_shared<const Type>(Type{Kind::kBase, 0, "bool", nullptr, nullptr});

TypePtr variable(int number) { return std::make_shared<const Type>(Type{Kind::kVar, number, "", nullptr, nullptr}); }

TypePtr function(TypePtr left, TypePtr right) {
  return std::make_shared<const Type>(Type{Kind::kFun, 0, "", std::move(left), std::move(right)});
}

// A type as text; a function type on the left of an arrow gets brackets.
std::string show(const TypePtr& ty) {
  if (ty->kind == Kind::kVar) {
    return "t" + std::to_string(ty->number);
  }
  if (ty->kind == Kind::kBase) {
    return ty->name;
  }
  std::string left = show(ty->left);
  if (ty->left->kind == Kind::kFun) {
    left = "(" + left + ")";
  }
  return left + " -> " + show(ty->right);
}

// A part of the expression: its node in the picture, what the node says and its type.
struct Part {
  TracedNode* view;
  std::string label;
  TypePtr type;
};

// The equations collected from an expression and the substitution that solves them so far.
class Inference {
 public:
  explicit Inference(Tracer& t)
      : t_(t),
        tree_(t.nodes("expression", "tree")),
        equations_(t.table("equations", {}, {"number"})),
        substitution_(t.table("substitution", {}, {"from equation"})) {}

  const std::vector<Part>& parts() const { return parts_; }

  // Walk the expression, giving each part a type variable and writing down what its shape demands.
  // `names` and `types` are the variables in scope, innermost last. Returns the part's node and type.
  Part generate(const Json& expression, std::vector<std::string>& names, std::vector<TypePtr>& types) {
    const std::string kind = expression[0].as_string();
    if (kind == "int") {
      const Part part = node(std::to_string(expression[1].as_int()));
      require(part.type, kInt, part.view);
      return part;
    }
    if (kind == "true" || kind == "false") {
      const Part part = node(kind);
      require(part.type, kBool, part.view);
      return part;
    }
    if (kind == "var") {
      const std::string name = expression[1].as_string();
      const Part part = node(name);
      int position = static_cast<int>(names.size()) - 1;
      while (position >= 0 && names[position] != name) {
        position--;
      }
      if (position < 0) {
        throw std::invalid_argument(name + " is not defined");
      }
      require(part.type, types[position], part.view);
      return part;
    }
    if (kind == "fun") {  // fun x. body
      const Part part = node("fun " + expression[1].as_string());
      const TypePtr parameter = fresh();
      names.push_back(expression[1].as_string());
      types.push_back(parameter);
      const Part body = generate(expression[2], names, types);
      names.pop_back();
      types.pop_back();
      part.view->set_child("0", body.view);
      require(part.type, function(parameter, body.type), part.view);
      return part;
    }
    if (kind == "app") {  // f x
      const Part part = node("apply");
      const Part callee = generate(expression[1], names, types);
      part.view->set_child("0", callee.view);
      const Part argument = generate(expression[2], names, types);
      part.view->set_child("1", argument.view);
      require(callee.type, function(argument.type, part.type), part.view);
      return part;
    }
    if (kind == "add") {  // a + b
      const Part part = node("+");
      const Part first = generate(expression[1], names, types);
      part.view->set_child("0", first.view);
      const Part second = generate(expression[2], names, types);
      part.view->set_child("1", second.view);
      require(first.type, kInt, part.view);
      require(second.type, kInt, part.view);
      require(part.type, kInt, part.view);
      return part;
    }
    if (kind == "if") {  // if c then a else b
      const Part part = node("if");
      const Part condition = generate(expression[1], names, types);
      part.view->set_child("0", condition.view);
      const Part then = generate(expression[2], names, types);
      part.view->set_child("1", then.view);
      const Part otherwise = generate(expression[3], names, types);
      part.view->set_child("2", otherwise.view);
      require(condition.type, kBool, part.view);
      require(then.type, otherwise.type, part.view);
      require(part.type, then.type, part.view);
      return part;
    }
    throw std::invalid_argument("unknown kind of expression: " + kind);
  }

  // A type with every solved variable replaced by what it stands for, all the way down.
  TypePtr apply(TypePtr ty) const {
    ty = resolve(ty);
    if (ty->kind == Kind::kFun) {
      return function(apply(ty->left), apply(ty->right));
    }
    return ty;
  }

  // Unify the two sides of each equation in turn; equations between function types add two more.
  // Returns "" when every equation holds, or a description of the first one that cannot.
  std::string solve() {
    int k = 0;
    while (k < static_cast<int>(left_.size())) {
      equations_.mark(k, 0, "active");
      const TypePtr left = resolve(left_[k]);
      const TypePtr right = resolve(right_[k]);
      t_.set("unify", show(left) + " with " + show(right));
      std::string problem;
      if (left->kind == Kind::kVar && right->kind == Kind::kVar && left->number == right->number) {
        // the two sides are already the same variable
      } else if (left->kind == Kind::kVar) {
        if (occurs(left->number, right)) {
          problem = show(left) + " = " + show(apply(right)) + " would make " + show(left) + " contain itself";
        } else {
          bind(left->number, right, k);
        }
      } else if (right->kind == Kind::kVar) {
        if (occurs(right->number, left)) {
          problem = show(right) + " = " + show(apply(left)) + " would make " + show(right) + " contain itself";
        } else {
          bind(right->number, left, k);
        }
      } else if (left->kind == Kind::kFun && right->kind == Kind::kFun) {
        TracedNode* origin = origin_[k];
        require(left->left, right->left, origin);
        require(left->right, right->right, origin);
      } else if (left->kind != right->kind || left->name != right->name) {
        problem = show(left) + " cannot equal " + show(right);
      }
      if (!problem.empty()) {
        equations_.mark(k, 0, "rejected");
        origin_[k]->mark("rejected");
        return "equation " + std::to_string(k + 1) + " cannot hold: " + problem;
      }
      equations_.mark(k, 0, "visited");
      k++;
    }
    t_.set("unify", Json());
    return "";
  }

 private:
  // A type variable not used before.
  TypePtr fresh() {
    binding_.push_back(nullptr);
    return variable(static_cast<int>(binding_.size()) - 1);
  }

  // Add the equation left = right to the list.
  void require(const TypePtr& left, const TypePtr& right, TracedNode* origin) {
    left_.push_back(left);
    right_.push_back(right);
    origin_.push_back(origin);
    const int row = equations_.add_row(show(left) + " = " + show(right));
    equations_.set(row, 0, row + 1);
  }

  // A node of the expression tree and the type variable that stands for its type.
  Part node(const std::string& label) {
    TracedNode* view = tree_.create(0, label);
    const TypePtr ty = fresh();
    view->note(show(ty));
    parts_.push_back({view, label, ty});
    return parts_.back();
  }

  // Follow the substitution from a variable to what it stands for, as far as it is known.
  TypePtr resolve(TypePtr ty) const {
    while (ty->kind == Kind::kVar && binding_[ty->number] != nullptr) {
      ty = binding_[ty->number];
    }
    return ty;
  }

  // Whether a variable appears anywhere inside a type, once the substitution is applied.
  bool occurs(int variable, TypePtr ty) const {
    ty = resolve(ty);
    if (ty->kind == Kind::kVar) {
      return ty->number == variable;
    }
    if (ty->kind == Kind::kFun) {
      return occurs(variable, ty->left) || occurs(variable, ty->right);
    }
    return false;
  }

  // Extend the substitution: from now on the variable stands for the type.
  void bind(int variable, const TypePtr& ty, int equation) {
    binding_[variable] = ty;
    const int row = substitution_.add_row("t" + std::to_string(variable) + " := " + show(ty));
    substitution_.set(row, 0, equation + 1);
  }

  Tracer& t_;
  std::vector<TypePtr> left_;  // equation k says left_[k] = right_[k]
  std::vector<TypePtr> right_;
  std::vector<TracedNode*> origin_;  // the part of the expression each equation came from
  std::vector<TypePtr> binding_;     // binding_[v] is what variable v stands for, once known
  std::vector<Part> parts_;          // every part of the expression, in the order they were met
  TracedNodes tree_;
  TracedGrid equations_;
  TracedGrid substitution_;
};

void run(const Json& input, Tracer& t) {
  t.legend("rejected", "Cannot hold");
  t.legend("visited", "Solved");
  t.legend("done", "Typed");
  t.note("Expression: " + input["text"].as_string());
  Inference inference(t);
  std::vector<std::string> names;
  std::vector<TypePtr> types;
  const Part whole = inference.generate(input["expression"], names, types);
  const std::string problem = inference.solve();
  if (!problem.empty()) {
    t.note("Type error, " + problem);
    return;
  }
  for (const Part& part : inference.parts()) {
    part.view->mark("done");
    t.note(show(part.type) + " = " + show(inference.apply(part.type)) + ", the type of " + part.label);
  }
  t.note("The expression has type " + show(inference.apply(whole.type)));
}

ALGOVIZ_TOPIC("developer-tools/type-inference", run)

}  // namespace
