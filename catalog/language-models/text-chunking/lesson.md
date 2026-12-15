## The idea

A retrieval system does not index whole documents. It cuts each one into pieces, gives every
piece its own embedding or keyword entry, and later retrieves pieces, not documents.
**Chunking** is that cutting. It decides what the smallest retrievable unit of text is, and
everything downstream inherits the decision: a chunk is found or missed as a whole, and it
enters a prompt as a whole.

Two methods run here, one after the other, on the same short document.

- **Fixed size with overlap.** Take `size` tokens, then start the next chunk `size - overlap`
  tokens further on. With an overlap of 0 the chunks sit end to end; with a positive overlap
  each chunk repeats the last few tokens of the one before.
- **Boundary-aware.** Take up to `limit` tokens, then back off to the best place to stop
  within reach: the last paragraph end if there is one, otherwise the last sentence end,
  otherwise nowhere better than the limit itself.

A token here is a whitespace-separated word. Real systems count the tokens of the model that
will read the chunk, which are usually pieces of words, but the cutting works the same way.

Everything on screen is the real mechanism; no language model is involved in this topic. One
thing is added for teaching: each input names a **fact**, a sentence that a later question
would need. A real chunker has no idea which sentences matter.

The table has one column for each token of the document. The row "ends" shows S under a
token that ends a sentence and P under one that ends a paragraph, and the row "fact" marks
the fact's tokens. Each chunk is then a row of its own, numbering the tokens it takes: 1, 2,
3 and so on. In the boundary rows you can watch the back-off: the row first fills up to the
limit, then the tokens after the chosen break are taken away again. The last column says
whether a chunk holds "all" of the fact or only "part".

## Why it works

A fact that is split across two chunks is whole in neither. Each half is embedded with
unrelated text around it, a question about the fact may match neither half well, and even
if one half is retrieved the reader gets half a sentence.

**A fixed split cuts a fact in half; the boundary split keeps it whole** shows both methods
on fourteen tokens. Eight tokens per chunk puts the cut after "expires in", so "The code
expires in ten minutes." is part in the first fixed chunk and part in the second. The
boundary method, with the same limit of eight, backs off to the sentence end each time and
produces the three sentences as three chunks.

**The same split with an overlap of four tokens** is the usual repair for fixed sizes. The
second chunk now starts four tokens earlier and holds the whole fact. The price is visible
too: three chunks instead of two, holding 22 tokens for a document of 14.

**Two paragraphs: back off to the paragraph end** shows why the paragraph end is preferred
over the sentence end. With a limit of 13 the first chunk could run on to "euros.", a
sentence end, but stops at the end of the first paragraph instead. Each chunk is then about
one plan. The fixed split of nine tokens puts the word "Plan" at the end of one chunk and
"B costs forty euros." at the start of the next.

**A sentence longer than the limit has to be cut** is the boundary method's limit. No
sentence end is within six tokens, so it cuts at the limit, exactly as the fixed method
does, and the fact is in pieces either way.

## Cost

| Measure | Cost |
|---|---|
| Fixed size | O(n) for n tokens; about (n - overlap) / (size - overlap) chunks |
| Storage with overlap | the text is stored about size / (size - overlap) times over |
| Boundary-aware | O(n): each chunk looks back over at most `limit` tokens, and any three chunks in a row cover at least `limit` tokens |
| Memory | O(n) |

The cutting itself is cheap. The real cost of a chunking choice is paid later: every chunk
is embedded and stored, and every retrieved chunk spends tokens of a prompt.

## Pitfalls

- **Overlap must be smaller than size.** Otherwise the next chunk starts where this one did,
  or earlier, and the loop never ends. The code relies on the input respecting this.
- **Overlap makes near-copies.** Two overlapping chunks can both be retrieved for the same
  question and fill the prompt with the same words twice. Reranking for diversity exists
  partly to undo this.
- **Small chunks lose their context.** "It has five seats." is useless without knowing which
  plan "It" is. Boundary-aware chunks are also uneven: here some are four tokens long.
- **Large chunks blur.** A chunk about five things has an embedding that points clearly at
  none of them, and it costs more of the prompt when retrieved.
- **Finding sentence ends is harder than it looks.** This code treats any token ending in a
  full stop, question mark or exclamation mark as a sentence end. "e.g.", "3.5" and "Dr."
  break that rule.
- **The "fact held" column is hindsight.** It is a check added for the lesson. In a real
  system the only way to know whether chunking cut something important is to test retrieval
  with real questions.

## In practice

Most systems split recursively, in the order shown here and with more levels: sections, then
paragraphs, then sentences, then a hard cut, each tried only when the piece is still too
large. Chunks of a few hundred tokens with a modest overlap are a common starting point,
adjusted by measuring retrieval quality on real questions. Many systems also attach the
document title or section heading to each chunk, so that a chunk still says what it is about.

Source code is chunked along its own boundaries: functions, classes and blocks, found with a
parser. Cutting a function in half is the code equivalent of cutting a sentence in half.
