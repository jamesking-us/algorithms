## The idea

An agent that fails a task and simply tries again tends to fail the same way: nothing it
knows has changed. **Reflexion** adds one thing between attempts. An **evaluator** looks at
the failed attempt and says what went wrong. That is turned into a short **lesson** in
words, the lesson is stored in a **memory**, and the next attempt starts with the lessons
in front of it. Nothing is retrained. The agent improves between attempts only through the
text it is given.

The task here is a bug fix in five steps, three of which have a tempting wrong way: time
zones, leap years and empty input. The table `attempts` has a row per attempt and a column
per step, showing `ok` where the step was done right and `bad` where the attempt fell into
the pitfall. The cell the evaluator blames is marked. The table `lessons` lists each lesson
with the attempt that produced it, and marks lessons that are wrong or no longer in memory.
The chart then repeats the whole loop for 200 episodes, with lessons and as **blind
retries** from the same random draws, and plots the share of episodes solved within 1, 2,
3, … attempts.

What is real: the loop, the memory, its capacity limit and its replacement rule, and the
comparison. What is a stand-in: the agent and the evaluator. The "agent" is a rule with
dice: at each step it takes the wrong way with a fixed chance (90%, 85% and 90% at the three
pitfalls) unless a lesson in memory tells it to avoid one way, in which case it takes the
other. The "evaluator" is code that reports the first step done wrong. No model is called.

## Why it works

A failure contains information, and a blind retry throws it away. If the evaluator names a
real mistake and the agent heeds the lesson, that mistake is not made again, so each failure
removes one way to fail. With p pitfalls the loop needs at most p + 1 attempts. Blind
retries must avoid all p by luck in a single attempt, and with these chances that happens
about once in 670 attempts.

- **lessons-three-pitfalls**: attempt 1 falls at time zones and at empty input; the
  evaluator names the first. Attempt 2 gets time zones right and falls at leap years.
  Attempt 3 falls at empty input. Attempt 4 passes with three lessons in memory. Over 200
  episodes, every one is solved within four attempts.
- **blind-retries**: the same task and the same random draws with no memory. Six attempts,
  and time zones goes wrong in all six. Over 200 episodes of six attempts, 4 are solved.
- **wrong-lesson**: the evaluator is wrong 35% of the time: it blames a step that was done
  right. In attempt 3 it blames "run the tests". The lesson "do it another way" pushes
  attempts 4 and 5 into running only the fast tests, a mistake the agent was not making
  before. Two more attempts go to undoing the damage, and the task is solved on attempt 6.
  Over 200 episodes of up to eight attempts, 132 are solved: far better than blind retries,
  and far worse than with an honest evaluator.
- **memory-limit**: the memory holds two lessons and the task has three pitfalls. Each new
  lesson pushes out the oldest, whose mistake then returns: the blamed cell walks from time
  zones to leap years to empty input and round again, and none of the eight attempts
  passes. Across 200 episodes about half are solved, the ones where the agent happens to
  avoid the unprotected pitfall by luck.

## Cost

Every attempt is a full run of the task plus a run of the evaluator, and those dominate.
With an honest evaluator that reports one mistake at a time, p pitfalls cost up to p + 1
attempts. The memory costs O(p) short lessons, and they are read on every attempt, so the
prompt grows with them. Looking up the lesson for a step is a scan of the memory, O(p).

## Pitfalls

- **The agent is dice.** Here a lesson always works: the stand-in never ignores one and
  never misreads one. A real model can do both, and a vague lesson ("be more careful")
  changes nothing. The 200 of 200 on screen is a property of the stand-in.
- **The evaluator is the ceiling.** Here it reads the right answer off the script. In real
  use the signal is a failing test, an error message or a model's own critique of its
  work. A critique with nothing external behind it can explain a failure confidently and
  wrongly, and **wrong-lesson** shows that a wrong lesson is worse than none.
- **One mistake per attempt is slow.** This evaluator names only the first wrong step, so
  three pitfalls take three failed attempts. Feedback that lists every failure shortens
  the loop.
- **Memory needs a policy.** Lessons pile up, contradict each other and go out of date.
  Dropping the oldest, as here, is the simplest rule and **memory-limit** shows its cost.
  The **Agent memory: scoring what to recall** topic covers choosing what to keep.
- **Lessons fit the task they came from.** A lesson learned on one task can mislead on the
  next. Keep the scope of a lesson with the lesson.
- **Attempts with feedback are not attempts without.** If the evaluator uses the
  benchmark's own tests, a result after four tries has seen the answers three times. It
  cannot be compared with a first-try pass rate; the **pass@k and pass^k** topic separates
  these.

## In practice

The method was named by Noah Shinn and co-authors in 2023, who called the lessons verbal
reinforcement: feedback kept as text in an episodic memory instead of as weight updates.
The pattern is now ordinary in coding agents, where the evaluator is real: run the tests,
read the failures, write down what was learned, try again. Many tools also keep a notes
file that persists between sessions, which is the same memory with a longer life. The
**Evaluator-optimizer loop** topic shows the neighbouring pattern, in which feedback
revises one draft within an attempt; Reflexion's addition is the memory that carries across
attempts.
