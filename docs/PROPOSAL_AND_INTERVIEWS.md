# Proposal and interview summary

## Proposal (Sep 24, 2026, as submitted)

The situation right now is that even if students are lost, many of them do not feel comfortable enough to raise their hand to ask questions, or professors move on too quickly in order to complete their lectures on time. Our project would address this issue by letting students signal when they are lost throughout a lecture. Both professors and students would be able to see the timeline afterwards of when lectures were particularly confusing. Professors could use this feedback to learn what they might need to amend and reword, and students could see where the class overall was confused, making it easier for them to know what they need to review. The users of this product would be both professors and students, who we can find around the campus.

## Interviews (Sep 2026)

We interviewed one student and one professor, in pairs (one lead interviewer, one note taker). We asked how they deal with confusion in lecture today, not about the app. Full question lists and notes were submitted with P1 Requirements.

### Student (electrical engineering major)

- **Confusion builds up.** It gets worse as the quarter goes on, because professors build on earlier material. Fast lectures and a professor facing the whiteboard make it hard to stop and ask.
- **Hands get missed.** In big lecture halls, and even in small rooms, the professor doesn't always see a raised hand.
- **Social pressure decides whether they ask.** Nobody wants to make the professor backtrack. They won't ask if the question seems small or basic, or if the class is behind schedule. If a professor seems unwilling to teach, asking is harder still.
- **Small questions get lost.** They mark questions in their notes, but small ones are forgotten or never reviewed.
- **Exit forms work because answers are guaranteed.** One professor collects an end-of-class form and answers the common questions in the next class, which the student finds helpful. Filling in a form during class is too much overhead, though. Jotting a few words quickly would be fine.
- **Desk space is tight.** Most desks fit one device, so the app has to be quick to use alongside notes, possibly on a phone. It must never lose what was typed.
- **Anonymity helps.** Most students would rather ask anonymously. The downside: the professor can't check whether an anonymous asker now understands.
- **Recordings are useful when they're findable.** They review recordings and slides, and a recording is most useful when you can get straight to the part you need.

### Professor (environmental studies; large lower-division and small upper-division classes)

- **Signals are only visual.** The professor reads faces to tell whether the class is following. That works in small rooms and fails in large or deep ones.
- **Silence is hard to read.** After asking "any questions?", they wait 15 to 20 seconds, because some students need time before they speak up.
- **The same few students dominate.** A handful of students do most of the talking, and the professor wants a way for everyone to contribute.
- **Gaps show up too late.** Sometimes nobody knows a student is behind until the midterm. The students who come to office hours are often not the ones who need to.
- **No feedback tool yet, and no time for much extra work.** They would "love" a way for students to submit clarification questions, as long as it doesn't add much work for them.
- **Pacing.** They feel pushed to go fast to hold attention, and worry about skipping detail.
- **Biggest challenge (confirmed with them):** knowing where students need help early enough, giving students several ways to take part, and still keeping lectures engaging.

### What we built from this

| Finding | Feature |
|---|---|
| Students don't raise their hand; hands get missed | One-tap **I'm Lost** and typed questions during a live session |
| Social pressure; most students would rather stay anonymous | Course **Anonymous** setting: classmates don't see who asked; the educator still can |
| Small questions get forgotten | Questions are saved the moment they are typed, and students can edit or delete their own while live |
| Exit forms work because answers are guaranteed | After the session: everyone can answer, the educator's answers come first, and the asker is notified |
| Professor can't tell when the class is lost; gaps found too late | The educator's live counts and the **confusion timeline** (Lost presses and questions per minute, peak minute marked) |
| Recordings are hard to navigate | **Panopto link**: click a timeline bar or a question to play that moment of the lecture |
| Little time for extra work | Link the course's Panopto folder once; after each lecture, **Find recording** matches the video and its start time automatically |
| Must fit beside notes and never lose work | A small, simple live page; the server saves every press and question at once |

Primary personas from P1 were a shy first-year student in large intro classes and a teaching professor with small, discussion-based classes who is open to new tools.
