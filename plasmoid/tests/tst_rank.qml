// qmltestrunner -input plasmoid/tests: the panel row holds the pinned items plus the most used ones, keeps a
// stable order, adds items asking for attention, and leaves passive and hidden items out
import QtQuick
import QtTest
import "../io.github.hengxin666.hxisland.tray/contents/ui/rank.js" as Rank

TestCase {
    name: "Rank"
    readonly property real day: 24 * 3600 * 1000
    readonly property real now: 1000 * day

    function entries() {
        return [{ itemId: "d", title: "Delta", status: 2, index: 0 }, { itemId: "b", title: "Bravo", status: 2, index: 1 },
                { itemId: "c", title: "Charlie", status: 1, index: 2 }, { itemId: "a", title: "Alpha", status: 2, index: 3 },
                { itemId: "e", title: "Echo", status: 3, index: 4 }];
    }
    function ids(list) {
        return list.map(e => e.itemId).join(",");
    }

    function test_unused_fill_by_title() {
        compare(ids(Rank.inline(entries().filter(e => e.status !== 3), {}, now, [], [], 3)), "a,b,d");
    }
    function test_most_used_get_the_slots() {
        const usage = { e: { score: 5, last: now }, d: { score: 2, last: now } };
        compare(ids(Rank.inline(entries(), usage, now, [], [], 2)), "d,e");
    }
    function test_more_use_does_not_reshuffle_the_row() {
        const before = { e: { score: 5, last: now }, d: { score: 4, last: now } };
        const after = { e: { score: 5, last: now }, d: { score: 9, last: now } };
        compare(ids(Rank.inline(entries(), before, now, [], [], 2)), ids(Rank.inline(entries(), after, now, [], [], 2)));
    }
    function test_old_use_decays_below_recent() {
        const usage = { a: { score: 3, last: now - 60 * day }, e: { score: 1, last: now } };
        compare(ids(Rank.inline(entries(), usage, now, [], [], 1)), "e");
    }
    function test_pinned_come_first_and_do_not_take_slots() {
        const usage = { a: { score: 9, last: now } };
        compare(ids(Rank.inline(entries(), usage, now, ["e", "c"], [], 1)), "e,c,a");
        compare(ids(Rank.inline(entries(), usage, now, ["e"], [], 0)), "e");
    }
    function test_passive_never_inline_unless_pinned() {
        const usage = { c: { score: 50, last: now } };
        compare(ids(Rank.inline(entries(), usage, now, [], [], 1)), "a,e");
    }
    function test_attention_joins_the_row_while_it_asks() {
        const list = entries();
        compare(ids(Rank.inline(list, {}, now, [], [], 1)), "a,e");
        list[4].status = 2;
        compare(ids(Rank.inline(list, {}, now, [], [], 1)), "a");
        list[4].status = 3;
        compare(ids(Rank.inline(list, {}, now, [], ["e"], 1)), "a");
    }
    function test_popup_pinned_then_by_title() {
        compare(ids(Rank.order(entries(), { d: { score: 9, last: now } }, now, ["e"], [])), "e,a,b,c,d");
    }
    function test_hidden_shown_nowhere() {
        compare(ids(Rank.order(entries(), {}, now, ["a"], ["a", "b"])), "c,d,e");
        compare(ids(Rank.inline(entries(), {}, now, ["a"], ["a", "b"], 5)), "d,e");
    }
    function test_bump_adds_to_decayed_score() {
        const u = Rank.bumped({ score: 4, last: now - 14 * day }, now);
        fuzzyCompare(u.score, 3, 1e-9);
        compare(u.last, now);
    }
}
