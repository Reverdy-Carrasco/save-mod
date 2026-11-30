/* The pack `save mod`, version 13: the disk mode's stubs of mtp.cpp (OS 1.7.3+0). Each place is an 8-byte JUMP.a
 * that lands here with the registers as the firmware left them; profile.json names both places in words and sums.
 *
 *      folder population  0x8fcaf730   the test that ends the loop over track_1.wav .. track_4.wav in the builder of
 *                         a tape's folder, and the first load behind it. The stub makes the same test with the same
 *                         bound; at the loop's end it calls save_mod_mtp_add(the folder, the tape from 1), then does
 *                         the displaced load and goes on at 0x8fcaf738. Where it is entered: the folder's node is the
 *                         word at FP + 8, the tape's number from 1 is R4 (the number the firmware's own user/tape%02d.json
 *                         is named with), the track counter is R6. R4 and R5 are read further on: mtp.cpp's C keeps
 *                         them. The function's frame holds 20 bytes for the calls it makes: the call uses the first 12.
 *      name lookup        0x8fcbbb86   the test of the comparison with track_4.wav's answer, and the first steps of
 *                         the not-found way out. A match goes on at 0x8fcbbb96 as in the firmware. Otherwise the stub
 *                         calls save_mod_mtp_lookup(the behaviour, R6; the name, R7); with an answer it leaves the
 *                         lookup itself with the object (the frame's 12 bytes, R7:5, UNLINK, RTS, as the firmware's
 *                         found way out does); with 0 it goes on with the firmware's not-found way out at 0x8fcbbb8e.
 *                         The lookup's frame holds 12 bytes for the calls it makes.
 */
.set POPULATE_LOOP,       0x8fcaf70c
.set POPULATE_CONTINUE,   0x8fcaf738
.set NAME_FOUND,          0x8fcbbb96
.set NAME_NOT_FOUND,      0x8fcbbb8e

.section .text
.align 2

.global save_mod_mtp_populate
.type save_mod_mtp_populate, STT_FUNC
save_mod_mtp_populate:
    R3 = 4;                             /* the firmware's own test, with its own bound */
    CC = R6 < R3;
    IF CC JUMP .Lpopulate_loop;
    R0 = [FP + 0x8];                    /* the tape's folder */
    R1 = R4;                            /* the tape, from 1 */
    CALL save_mod_mtp_add;
    R0 = [FP - 0x68];                   /* the displaced load */
    P2.H = POPULATE_CONTINUE;
    P2.L = POPULATE_CONTINUE;
    JUMP (P2);
.Lpopulate_loop:
    P2.H = POPULATE_LOOP;
    P2.L = POPULATE_LOOP;
    JUMP (P2);
.size save_mod_mtp_populate, .-save_mod_mtp_populate

.global save_mod_mtp_name
.type save_mod_mtp_name, STT_FUNC
save_mod_mtp_name:
    CC = R0 == 0;                       /* the comparison with "track_4.wav" */
    IF CC JUMP .Lname_found;
    R0 = R6;                            /* the tape folder's behaviour */
    R1 = R7;                            /* the name */
    CALL save_mod_mtp_lookup;           /* an object of the firmware's file class, or 0; R5-R7 kept */
    SP += 0xc;                          /* the displaced start of the way out */
    (R7:5) = [SP++];
    CC = R0 == 0;
    IF CC JUMP .Lname_not_found;
    UNLINK;                             /* the lookup's own end, with our object in R0 */
    RTS;
.Lname_not_found:
    P2.H = NAME_NOT_FOUND;
    P2.L = NAME_NOT_FOUND;
    JUMP (P2);
.Lname_found:
    P2.H = NAME_FOUND;
    P2.L = NAME_FOUND;
    JUMP (P2);
.size save_mod_mtp_name, .-save_mod_mtp_name
