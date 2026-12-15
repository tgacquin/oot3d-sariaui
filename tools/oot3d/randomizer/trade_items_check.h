// SPDX-License-Identifier: GPL-2.0-or-later
// Run the released ownership setter and native inventory sprite registration.
static void CheckTradeItems(const char* executable) {
    namespace T=R::TradeItems;
    Env e;
    std::ifstream code(executable,std::ios::binary);assert(code);
    code.read(reinterpret_cast<char*>(e.bytes.data()+0x100000),0x4c7000);
    assert(R::CodeMatches(e));
    R::WriteBytes(e,R::GuestBase,R::Data().bytes);
    Dynarmic::A32::UserConfig cfg;cfg.callbacks=&e;
    Dynarmic::A32::Jit cpu(cfg);e.cpu=&cpu;
    constexpr U32 play=0xc00000,manager=0xcb0000,mesh=0xcc0000,uv=0xcd0000;
    constexpr U32 ui=OOT3D::PauseMenu::UI,inventory=T::Save+0x8c;
    e.Write(ui+0xc,play);e.Write(ui+0x14,1);e.Write(ui+0x20,0);e.Write(ui+0x24,1);
    e.Write(play+0x100,3);e.Write(0x54ac4c,0x01000000);
    e.Write(T::Items+0x34,2);e.Write(T::Items+0x50,~0u);e.Write(T::Items+0x64,1);
    e.Write(T::Items+0x3c,manager);e.Write(manager+0x10c,mesh);
    e.Put<float>(mesh+4,512);e.Put<float>(mesh+8,512);e.Write(mesh+0x14,uv);
    e.Write(T::Save+4,0);e.Put<uint8_t>(T::Save+0x13a2+1,T::AdultSlot);
    e.Put<uint8_t>(inventory+T::AdultSlot,0x2f);
    assert(R::Instruction(R::TradeMenuSite.pc,R::TradeMenuSite.instruction)==R::TradeMenuSite.instruction);
    R::active=true;
    e.Run("SaveFile_SetTradeItemAsOwned",0x2f);
    assert(!T::Hovered(e).next);
    e.Run("SaveFile_SetTradeItemAsOwned",0x37);
    // Execute the original selection routine. Capture only its downstream
    // renderer/audio requests, whose resources are provided by the running game.
    unsigned model_id=0,message_id=0,sounds=0;
    e.Write(0x55a21c,1);
    e.mocks[0x31025c]=[]{};
    e.mocks[0x2e112c]=[&]{model_id=cpu.Regs()[1];};
    e.mocks[0x2cd2b4]=[&]{message_id=cpu.Regs()[1];cpu.Regs()[0]=1;};
    e.mocks[0x340bdc]=[]{};
    // Run both the native pause mixer and PlaySound, including its randomizer
    // interception. Supply one archive entry and stop at voice allocation.
    constexpr U32 archive_player=0xc10000,archive=0xc11000,reader=0xc12000;
    constexpr U32 info=0xc13000,table=info+0x40,entry=table+0x1000,players=0xc15000;
    constexpr U32 wood=OOT3D::MasterQuest::RandomizerToggleSound;
    const auto ext_save=R::Data().Find("gExtSaveData");
    e.Put<uint8_t>(ext_save.address+ext_save.size-9,1); // options[OPTION_ENABLESFX]
    e.Write(0x54abb4+8,archive_player);e.Write(archive_player,0x4ec67c);
    e.Write(archive_player+4,archive);e.Write(archive_player+0x24,players);
    e.Write(archive+4,reader);e.Write(reader+0x3c,info);e.Write(info+4,table-info);
    e.Write(table,0x12a);e.Write(table+8+8*0x129,entry-table);
    e.Write(entry,2);e.Write(entry+4,T::ItemPlayer);e.Write(entry+8,77);
    e.Write(entry+0x14,1u<<31); // One-shot sequence, user parameter zero.
    e.mocks[0x30efb0]=[]{};e.mocks[0x453fcc]=[]{};
    const auto channel=[&](U32 id) {return players+72*(id&0xffffff);};
    e.Put<float>(channel(T::SystemPlayer)+0x2c,1);
    e.Run(0x2ddfd0,1);
    assert(e.Get<float>(channel(T::ItemPlayer)+0x2c)==0);
    assert(e.Get<float>(channel(T::SystemPlayer)+0x2c)==1);
    U32 expected_player=T::SystemPlayer;
    e.mocks[0x4028b8]=[&]{
        auto& r=cpu.Regs();
        assert(e.Read(r[13]+0x64)==wood && r[0]==channel(expected_player));
        assert(e.Read(r[13]+0x44)==2 && e.Read(r[13]+0x54)==77);
        ++sounds;r[0]=0; // No live DSP in this test.
    };
    const auto feedback=[&](U32 item,unsigned count) {
        assert(message_id==0x700+item && sounds==count);
        assert(model_id==e.Get<uint8_t>(e.Read(0x2e9b48).value()+item));
        assert(e.Read(T::Items+0x6c)==item);
    };
    constexpr U32 vertices=0xce0000;
    e.Write(mesh+0xc,vertices);
    const auto draw=[&] {
        e.stop_at=R::TradeMenuSite.pc+4;
        e.setup=[&]{cpu.Regs()[4]=T::Items;cpu.Regs()[3]=0x12345678;cpu.ExtRegs()[0]=123;};
        e.Run(R::TradeMenuSite.pc);
        assert(cpu.Regs()[0]==e.Read(T::Items+0x34) && cpu.Regs()[3]==0x12345678 && cpu.ExtRegs()[0]==123);
        // Continue through the original selected-slot layout up to the draw.
        cpu.ClearCache();
        e.stop_at=0x434c08;
        e.setup=[&]{cpu.Regs()[4]=T::Items;};
        e.Run(R::TradeMenuSite.pc+4,2);
        if(T::Hovered(e).next) {
            const auto quad=vertices+48*e.Read(T::Items+0x64).value();
            assert(e.Get<float>(quad+12)-e.Get<float>(quad)==52);
        }
        cpu.ClearCache(); // The next pass stops at the earlier ABI check again.
    };
    draw();T::Click();draw();
    assert(e.Get<uint8_t>(inventory+T::AdultSlot)==0x37 && e.Get<float>(uv+32)>0);
    feedback(0x37,1);
    assert(e.trade_items.ItemHop(manager,1,1000)==0 && e.trade_items.ItemHop(manager,1,41000)==-3);
    assert(!e.trade_items.ItemHop(manager,2,41000) && !e.trade_items.ItemHop(mesh,1,41000));
    assert(!e.trade_items.ItemHop(manager,1,135000));
    const auto claim_uv=e.Get<float>(uv+32);
    draw();assert(e.Get<uint8_t>(inventory+T::AdultSlot)==0x37);
    T::Click();draw();
    assert(e.Get<uint8_t>(inventory+T::AdultSlot)==0x2f && e.Get<float>(uv+32)!=claim_uv);
    feedback(0x2f,2);
    T::Click();e.Write(T::Items+0x64,2);draw();e.Write(T::Items+0x64,1);draw();
    assert(e.Get<uint8_t>(inventory+T::AdultSlot)==0x2f);
    e.Write(T::Items+0x34,8);assert(!T::Hovered(e).next);e.Write(T::Items+0x34,2);
    // Child alternate obeys the egg, letter and borrowed-mask flags in old saves.
    e.Write(T::Save+4,1);e.Put<uint8_t>(T::Save+0x138a+1,T::ChildSlot);
    e.Put<uint8_t>(inventory+T::ChildSlot,T::WeirdEgg);
    e.Write(T::Ownership,1u<<16);assert(!T::Hovered(e).next);
    e.Write(T::Ownership,3u<<16);draw();T::Click();draw();
    assert(e.Get<uint8_t>(inventory+T::ChildSlot)==T::Letter);
    feedback(T::Letter,3);
    e.Write(T::Ownership,7u<<16);assert(T::Hovered(e).next==T::Chicken);
    e.Put<uint8_t>(inventory+T::ChildSlot,T::Chicken);
    e.Write(T::Save+0xf0c,8|(1u<<24));assert(T::Hovered(e).next==T::SoldOut);
    e.Write(T::Items+0x64,5);e.Put<uint8_t>(T::Save+0x138a+5,T::ChildSlot);
    assert(!T::Hovered(e).next);
    e.Write(T::Save+0xefc,1u<<12);assert(T::Hovered(e).next==T::Keaton);
    assert(sounds==3);
    // Two visible cells may refer to the same underlying trade slot. With
    // three adult items, switch cells on each press and check both drawn icons.
    e.Write(T::Save+4,0);
    e.Put<uint8_t>(T::Save+0x13a2+2,T::AdultSlot);
    e.stop_at=Env::Stop;
    for(U32 id:{0x2fu,0x31u,0x37u})e.Run("SaveFile_SetTradeItemAsOwned",id);
    std::array<float,3> seen_uv{};
    unsigned presses=3;
    for(U32 i=0;i<3;++i) {
        constexpr std::array<U32,3> next{0x31,0x37,0x2f};
        e.Write(T::Items+0x64,1+i%2);
        draw();T::Click();draw();
        feedback(next[i],++presses);
        const float first=e.Get<float>(uv+32),second=e.Get<float>(uv+64);
        assert(first==second && e.Get<uint8_t>(inventory+T::AdultSlot)==next[i]);
        seen_uv[i]=first;
    }
    assert(seen_uv[0]!=seen_uv[1] && seen_uv[1]!=seen_uv[2] && seen_uv[2]!=seen_uv[0]);
    expected_player=T::ItemPlayer;
    e.stop_at=Env::Stop;
    e.setup=[&]{cpu.Regs()[3]=0x54ac20;e.Write(Env::SP,0x1148f8);e.Write(Env::SP+4,0x54ac24);};
    e.Run(T::PlaySound,wood,0,4);
    assert(sounds==presses+1);
    std::cout<<"Paused trade sound uses the system player; ordinary wood uses the item player\n";
    std::cout<<"Trade hover, original ownership flags, native icon UVs, wrap, child masks and stale clicks passed\n";
    R::active=false;T::hover=0;
}
