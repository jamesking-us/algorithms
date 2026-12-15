"""Retrieval-augmented generation: split a small corpus into chunks, find the chunks that best match
a question, put them in the prompt within a token budget, and answer from the prompt. The "model" is
a scripted stand-in that can only copy a sentence it was given. A token is a whitespace-separated word."""

from algoviz import TracedGrid, Tracer

OVERLAP, RANK, TOKENS, PROMPT = 0, 1, 2, 3
PIECE_TOKENS, TOTAL = 0, 1
SOURCE, CORRECT = 0, 1
STOPWORDS = ["a", "an", "the", "is", "are", "do", "does", "i", "my", "you", "your", "to", "of", "in", "on",
             "for", "and", "how", "what", "when", "can", "it", "be", "get"]
NO_ANSWER = "I do not know."


def words(text: str) -> list[str]:
    """The words of a text in lower case, with punctuation taken off."""
    found: list[str] = []
    word = ""
    for ch in text:
        if "A" <= ch <= "Z":
            word += chr(ord(ch) + 32)
        elif "a" <= ch <= "z" or "0" <= ch <= "9":
            word += ch
        elif ch == " " and word != "":
            found.append(word)
            word = ""
    if word != "":
        found.append(word)
    return found


def token_count(text: str) -> int:
    """How many whitespace-separated words the text has."""
    count = 0
    inside = False
    for ch in text:
        if ch != " " and not inside:
            count += 1
        inside = ch != " "
    return count


def split_into_chunks(documents: list[str]) -> list[str]:
    """One chunk per sentence: the text up to and including each full stop, question mark or exclamation mark."""
    chunks: list[str] = []
    for document in documents:
        sentence = ""
        for ch in document:
            if ch == " " and sentence == "":
                continue
            sentence += ch
            if ch in ".?!":
                chunks.append(sentence)
                sentence = ""
        if sentence != "":
            chunks.append(sentence)
    return chunks


def overlap(question: list[str], text: str) -> int:
    """How many different words of the question, stopwords aside, occur in the text."""
    text_words = words(text)
    counted: list[str] = []
    for word in question:
        if word not in STOPWORDS and word not in counted and word in text_words:
            counted.append(word)
    return len(counted)


def contains(text: str, phrase: str) -> bool:
    """Do the words of the phrase occur in the text, in a row?"""
    haystack = words(text)
    needle = words(phrase)
    if not needle:
        return False
    for start in range(len(haystack) - len(needle) + 1):
        if haystack[start : start + len(needle)] == needle:
            return True
    return False


def retrieve(table: TracedGrid, question: list[str], chunks: list[str], k: int) -> list[int]:
    """The k chunks that share most words with the question, best first. Chunks that share none are left out."""
    scores: list[int] = []
    ranked: list[int] = []
    for c in range(len(chunks)):
        scores.append(overlap(question, chunks[c]))
        table.set(c, OVERLAP, scores[c])
        if scores[c] == 0:
            continue
        place = len(ranked)
        while place > 0 and scores[c] > scores[ranked[place - 1]]:
            place -= 1
        if place < k:
            ranked.insert(place, c)
            if len(ranked) > k:
                ranked.pop()
    for position in range(len(ranked)):
        table.set(ranked[position], RANK, position + 1)
        table.mark(ranked[position], RANK, "frontier")
    return ranked


def assemble(t: Tracer, table: TracedGrid, prompt: TracedGrid, instructions: str, question: str,
             chunks: list[str], ranked: list[int], budget: int) -> list[int]:
    """Build the prompt: instructions, then retrieved chunks best first while they fit, then the question.

    The instructions and the question always go in, so their tokens are set aside first. A chunk
    goes in whole or not at all. Returns the chunks that went in.
    """
    used = token_count(instructions)
    row = prompt.add_row("instructions")
    prompt.set(row, PIECE_TOKENS, used)
    prompt.set(row, TOTAL, used)
    room = budget - used - token_count(question)
    t.set("room for chunks", room)
    included: list[int] = []
    for c in ranked:
        cost = token_count(chunks[c])
        table.set(c, TOKENS, cost)
        if cost > room:
            table.set_text(c, PROMPT, "out")
            table.mark(c, PROMPT, "rejected")
            continue
        room -= cost
        used += cost
        included.append(c)
        table.set_text(c, PROMPT, "in")
        table.mark(c, PROMPT, "done")
        row = prompt.add_row(f"C{c + 1}")
        prompt.set(row, PIECE_TOKENS, cost)
        prompt.set(row, TOTAL, used)
        t.set("room for chunks", room)
    used += token_count(question)
    row = prompt.add_row("question")
    prompt.set(row, PIECE_TOKENS, token_count(question))
    prompt.set(row, TOTAL, used)
    return included


def scripted_model(context: list[str], question: str) -> int:
    """The stand-in for a language model. It knows nothing of its own: it picks the context sentence
    that shares most words with the question, to copy out as its answer. Returns -1 if no sentence shares any."""
    asked = words(question)
    best = -1
    best_score = 0
    for i in range(len(context)):
        score = overlap(asked, context[i])
        if score > best_score:
            best = i
            best_score = score
    return best


def run(input: dict, t: Tracer) -> None:
    question = input["question"]
    chunks = split_into_chunks(input["documents"])
    t.legend("target", "Holds the answer")
    t.legend("frontier", "Retrieved")
    t.legend("done", "In the prompt")
    t.legend("rejected", "Left out: no room")
    t.legend("path", "Copied as the reply")
    table = t.table("chunks", [f"C{c + 1}: {chunks[c]}" for c in range(len(chunks))], ["overlap", "rank", "tokens", "prompt"])
    prompt = t.table("prompt", [], ["tokens", "total"])
    t.set("question", question)
    t.set("k", input["k"])
    t.set("token budget", input["budget"])

    # Only the checker knows where the answer is; retrieval and the stand-in do not.
    needed = -1
    for c in range(len(chunks)):
        if needed < 0 and contains(chunks[c], input["expected"]):
            needed = c
            table.mark(c, OVERLAP, "target")

    ranked = retrieve(table, words(question), chunks, input["k"])
    included = assemble(t, table, prompt, input["instructions"], question, chunks, ranked, input["budget"])

    choice = scripted_model([chunks[c] for c in included], question)
    reply = NO_ANSWER if choice < 0 else chunks[included[choice]]
    answer = t.table("reply", [], ["source", "correct"])
    row = answer.add_row(reply)
    if choice >= 0:
        answer.set_text(row, SOURCE, f"C{included[choice] + 1}")
        table.mark(included[choice], PROMPT, "path")
    else:
        answer.set_text(row, SOURCE, "-")
    correct = choice >= 0 and contains(reply, input["expected"])
    answer.set_text(row, CORRECT, "yes" if correct else "no")
    if correct:
        answer.mark(row, CORRECT, "target")

    if correct:
        t.note(f"Grounded: the reply is copied from C{included[choice] + 1}, which is in the prompt and holds the fact")
    elif needed < 0:
        t.note("No chunk of the corpus holds the fact, so nothing retrieved could ground the reply")
    elif needed not in ranked:
        t.note(f"C{needed + 1} holds the fact but was not retrieved, so the reply has nothing to ground it")
    elif needed not in included:
        t.note(f"C{needed + 1} was retrieved but did not fit the token budget, so the reply has nothing to ground it")
    else:
        t.note(f"C{needed + 1} was in the prompt, but the stand-in copied another sentence that matches the question at least as well")
