---
name: grill
description: Interview the user in rounds of questions until every open decision is settled, showing each round as a page in the browser (Plannotator) where they answer, skip or add a note to each question and send all answers with one button. Use whenever Claude needs two or more decisions or facts that only the user can give (gathering requirements, before building a feature, choosing devices or platforms), or when the user asks to be grilled, interviewed or asked questions. One quick question can stay in chat.
---

# Grill

Ask what only the user can decide, in rounds, until nothing is left silently assumed. The method is adapted from the MIT-licensed `grilling` skill in [mattpocock/skills](https://github.com/mattpocock/skills); the page is [Plannotator](https://github.com/backnotprop/plannotator)'s question cards.

## The method

1. **Map the decisions as a tree.** Each decision can open further ones that depend on its answer.
2. **Ask the frontier.** A round holds every open decision whose prerequisites are already settled, about 8 at most. A question that depends on another one still open goes to a later round.
3. **Find facts yourself.** Look things up in the repo (`README.md`, `AGENTS.md`, the code), the home-automation repo or the web instead of asking. The user is asked only for decisions, wishes and facts nobody else has (their house, lamps, wiring, routines). Don't wait on a lookup for questions that don't depend on it.
4. **Recommend.** Every question with choices gets your recommended answer and a one-line reason.
5. **Repeat** with the new frontier after each round. Stop when it's empty, then sum up what was decided in a few lines and wait for the user's OK before acting on it.

## Writing a round

Write the round to `.questions/<YYYY-MM-DD> <topic> - round <n>.md` (git-ignored: answers may describe the user's home). Start with a `# <topic> - round <n>` heading and one or two lines of context, then one block per question:

```markdown
:::question
Which hub should run the automations?

Everything else (integrations, dashboards, scripts) depends on this choice. A local hub keeps working when the internet is down.

- [ ] Home Assistant on a small local machine — largest open-source ecosystem, runs offline
- [ ] A vendor cloud app (e.g. the bulbs' own app)
- [ ] Custom code

Recommended: Home Assistant on a small local machine
:::
```

- `:::question` for one choice, `:::question-multi` for several, `:::question-text` (or no choices) for free text.
- First line: the question. Then one to three plain sentences of context: what it affects, what you know, why you recommend it. The user arrives cold, so never send a bare question.
- Choices as `- [ ] label` or `- [ ] label — why`, in natural order (don't move yours first). The page always adds "Other", a note field and Skip.
- **Only questions.** Things the user must do (sign up, install, plug in, order) don't go on the page: guide the user through them in the session afterwards, one step per message, checking each result before the next (owner, 2026-12-15).
- Leave blank lines between the parts. The full syntax is in the `plannotator` skill under "Asking the reviewer questions".

## Showing it to the user

1. If you have a `plannotator` tool (possibly listed as `mcp__plannotator__plannotator`, maybe behind tool search), call it with `{ "action": "annotate", "target": "<file>" }`, then end your turn: the answers arrive as a message.
2. Otherwise, if `command -v plannotator` succeeds, run `plannotator annotate "<file>" --title "<topic> - round <n>"` in the background with a long timeout (up to 2 hours). Tell the user in one line that the round is ready, with the page's address as a clickable Markdown link if the command prints one (on this Mac it opens the browser by itself); read the output when it ends. Don't kill it; if it times out, run it again (drafts are kept).
3. If Plannotator isn't installed, ask the same round in chat: number each question, give your recommendation, and word it so "yes" accepts it. Mention once that installing Plannotator gives the browser page.

The answers come back as `### Qn. <question>` with `Answer:`, `Other:`, `Skipped` and any `Note:`. Read notes carefully: they often change the next round.

## After each round

- Write the decisions where they belong right away, so nothing lives only in the questions file: `README.md` for how the firmware behaves or is used, `AGENTS.md` for how work is done here and for decisions whose reason is worth remembering. Personal details of the home (addresses, credentials, who lives there) don't go in tracked files: this repo is public.
- A skipped question the work still needs is listed as open in the plan or in `AGENTS.md`, unless a later round can ask it better.
- Once the session is over and everything is recorded (decisions, and any evidence the answers carry), delete the round files.
- An empty or closed page with no answers is not consent: ask in chat whether to go on.
