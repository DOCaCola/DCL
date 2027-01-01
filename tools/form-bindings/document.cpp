#include "generator.hpp"
#include "load_operations.hpp"
#include "../../src/forms/dock_requirement.hpp"
#include <charconv>
#include <map>
#include <set>
#include <algorithm>
#include "../../src/persistence/value_conversion.hpp"
#include "../../src/persistence/form_tab_order.hpp"
#include "../../src/core/property_topology.hpp"

namespace DclBindings
{
	namespace
	{
		using namespace Dcl;

		// Spell validated values in their public document types. No locale or execution character set participates.
		class TDocumentWriter
		{
			TFormData* Data_;
			std::string Declarations_;
			std::size_t Next_ = 0;
			std::map<const TFormDocument*, std::size_t> Definitions_;
			std::string FrameInitializers_;

			template<class Char>
			static std::string Literal(std::basic_string_view<Char> Text)
			{
				const bool Wide = sizeof(Char) != 1;
				std::string Result = Wide ? "L\"" : "\"";
				bool AfterOctal = false;
				for (const auto Unit : Text)
				{
					const auto C = static_cast<std::make_unsigned_t<Char>>(Unit);
					if (AfterOctal && C >= '0' && C <= '9')
						Result += Wide ? "\" L\"" : "\" \"";
					AfterOctal = false;
					if (C >= 32 && C < 127 && C != '\\' && C != '"' && C != '?' && C != '#')
						Result += static_cast<char>(C);
					else if (C <= 255)
					{
						Result += '\\';
						for (int Shift : { 6, 3, 0 })
							Result += static_cast<char>('0' + ((C >> Shift) & 7));
						AfterOctal = true;
					}
					else
					{
						constexpr char Digits[] = "0123456789ABCDEF";
						Result += "\\x";
						for (int Shift : { 12, 8, 4, 0 })
							Result += Digits[(C >> Shift) & 15];
						Result += "\" L\"";
					}
				}
				return Result + '"';
			}

			template<class Char>
			std::string String(const std::basic_string<Char>& Value)
			{
				const std::string Type = sizeof(Char) == 1 ? "std::string" : "std::wstring";
				const std::basic_string_view<Char> Text(Value);
				if (Text.size() <= 1024)
				{
					const auto Encoded = Literal(Text);
					if (Text.find(Char{}) != Text.npos)
						return Type + "(" + Encoded + ", " + std::to_string(Text.size()) + ")";
					return Encoded;
				}
				if (Data_)
				{
					const bool Wide = sizeof(Char) != 1;
					const auto Offset = TFormData::Append(
						Wide ? Data_->Wide : Data_->Binary, { reinterpret_cast<const char*>(Text.data()), Text.size() * sizeof(Char) });
					return Type + "(" + (Wide ? "WideData" : "BinaryData") + " + " + std::to_string(Offset / sizeof(Char)) + ", " +
						std::to_string(Text.size()) + ")";
				}
				const auto Name = "Text_" + std::to_string(Next_++);
				Declarations_ += "\n\t\tinline " + Type + " " + Name + "()\n\t\t{\n\t\t\t" + Type + " Text;\n\t\t\tText.reserve(" +
					std::to_string(Text.size()) + ");\n";
				for (std::size_t I = 0; I < Text.size(); I += 1024)
				{
					const auto Chunk = Text.substr(I, 1024);
					Declarations_ += "\t\t\tText.append(" + Literal(Chunk) + ", " + std::to_string(Chunk.size()) + ");\n";
				}
				Declarations_ += "\t\t\treturn Text;\n\t\t}\n";
				return Name + "()";
			}

			std::string Expr(const std::string& V)
			{
				return String(V);
			}

			std::string Expr(const std::wstring& V)
			{
				return String(V);
			}

			std::string Expr(bool V)
			{
				return V ? "true" : "false";
			}

			template<std::integral T>
			std::string Expr(T V)
			{
				return std::to_string(V);
			}

			std::string Expr(double V)
			{
				char Text[64];
				const auto R = std::to_chars(Text, Text + sizeof(Text), V, std::chars_format::general);
				std::string Result(Text, R.ptr);
				if (Result.find_first_of(".eE") == Result.npos)
					Result += ".0";
				return Result;
			}

			template<class T>
			std::string Expr(const std::optional<T>& V)
			{
				return V ? Expr(*V) : "std::nullopt";
			}

			template<class... Ts>
			std::string Alternative(const std::variant<Ts...>& V)
			{
				return std::visit(
					[this](const auto& Item)
					{
						return Expr(Item);
					},
					V);
			}

			template<class Range>
			std::string Sequence(const Range& Items, std::string Type)
			{
				if (Items.empty())
					return Type + "{}";
				std::string Result = Type + "{ ";
				bool First = true;
				for (const auto& Item : Items)
				{
					if (!First)
						Result += ", ";
					Result += Expr(Item);
					First = false;
				}
				return Result + " }";
			}

			template<class... Ts>
			std::string Record(std::string Type, const Ts&... Fields)
			{
				std::array<std::string, sizeof...(Ts)> Values{ Expr(Fields)... };
				Type += "{ ";
				for (std::size_t I = 0; I < Values.size(); ++I)
				{
					if (I)
						Type += ", ";
					Type += Values[I];
				}
				return Type + " }";
			}

			std::string Expr(TAccessibleRole V)
			{
				return "Dcl::TAccessibleRole{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TSystemColor V)
			{
				return "Dcl::TSystemColor{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TDataGridFooter V)
			{
				return "Dcl::TDataGridFooter{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TDataGridPresentation V)
			{
				return "Dcl::TDataGridPresentation{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TDataGridEditor V)
			{
				return "Dcl::TDataGridEditor{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TDataGridColumnKind V)
			{
				return "Dcl::TDataGridColumnKind{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(THeaderAlignment V)
			{
				return "Dcl::THeaderAlignment{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TStatusBarPanelKind V)
			{
				return "Dcl::TStatusBarPanelKind{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TStatusBarPanelBevel V)
			{
				return "Dcl::TStatusBarPanelBevel{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TListSortIndicator V)
			{
				return "Dcl::TListSortIndicator{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TGridSizeStyle V)
			{
				return "Dcl::TGridSizeStyle{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TPenStyle V)
			{
				return "Dcl::TPenStyle{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TPenMode V)
			{
				return "Dcl::TPenMode{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TBrushStyle V)
			{
				return "Dcl::TBrushStyle{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TValueEditStyle V)
			{
				return "Dcl::TValueEditStyle{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TTrendScaleMode V)
			{
				return "Dcl::TTrendScaleMode{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TTrendLineStyle V)
			{
				return "Dcl::TTrendLineStyle{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TBitmapAlphaMode V)
			{
				return "Dcl::TBitmapAlphaMode{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(TImagePixelFormat V)
			{
				return "Dcl::TImagePixelFormat{ " + std::to_string(static_cast<int>(V)) + " }";
			}

			std::string Expr(const TControlGeometry& V)
			{
				return "Dcl::TControlGeometry{ " + Alternative(V) + " }";
			}

			std::string Expr(const TColorValue& V)
			{
				return "Dcl::TColorValue{ " + Alternative(V) + " }";
			}

			std::string Expr(const TFontValue& V)
			{
				return "Dcl::TFontValue{ " + Alternative(V) + " }";
			}

			std::string Expr(const TFormAccessibleText& V)
			{
				return "Dcl::TFormAccessibleText{ " + Alternative(V) + " }";
			}

			std::string Expr(TParentColor)
			{
				return "Dcl::TParentColor{}";
			}

			std::string Expr(TAutomaticAccessibleText)
			{
				return "Dcl::TAutomaticAccessibleText{}";
			}

			std::string Expr(TManagedGeometry)
			{
				return "Dcl::TManagedGeometry{}";
			}

			std::string Expr(TParentFont)
			{
				return "Dcl::TParentFont{}";
			}

			std::string Expr(TSystemMessageFont)
			{
				return "Dcl::TSystemMessageFont{}";
			}

			std::string Expr(const std::vector<std::string>& V)
			{
				return Sequence(V, "std::vector<std::string>");
			}

			std::string Expr(const std::vector<TGesturePoint>& V)
			{
				return Sequence(V, "std::vector<Dcl::TGesturePoint>");
			}

			std::string Expr(const std::vector<TTrendSeriesStyle>& V)
			{
				return Sequence(V, "std::vector<Dcl::TTrendSeriesStyle>");
			}

			std::string Expr(const TRgbColor& V)
			{
				return Record("Dcl::TRgbColor", V.Red, V.Green, V.Blue);
			}

			std::string Expr(const TFormExplicitAccessibleText& V)
			{
				return Record("Dcl::TFormExplicitAccessibleText", V.Text);
			}

			std::string Expr(const TExplicitFont& V)
			{
				return Record("Dcl::TExplicitFont", V.Family, V.PointSize64, V.Weight, V.Italic, V.Underline, V.StrikeOut);
			}

			std::string Expr(const TPixelPoint& V)
			{
				return Record("Dcl::TPixelPoint", V.X, V.Y);
			}

			std::string Expr(const TLogicalPoint& V)
			{
				return Record("Dcl::TLogicalPoint", V.X, V.Y);
			}

			std::string Expr(const TLogicalSize& V)
			{
				return Record("Dcl::TLogicalSize", V.Width, V.Height);
			}

			std::string Expr(const TChildGeometry& V)
			{
				return Record("Dcl::TChildGeometry", V.Position, V.Width, V.Height);
			}

			std::string Expr(const TFormGeometry& V)
			{
				return Record("Dcl::TFormGeometry", V.DesktopPosition, V.ClientSize);
			}

			std::string Expr(const TPenValue& V)
			{
				return Record("Dcl::TPenValue", V.Color, V.Width, V.Style, V.Mode);
			}

			std::string Expr(const TBrushValue& V)
			{
				return Record("Dcl::TBrushValue", V.Color, V.Style);
			}

			std::string Expr(const TControlScrollBarValue& V)
			{
				return Record("Dcl::TControlScrollBarValue", V.Increment, V.Margin, V.Range, V.Tracking, V.Visible);
			}

			std::string Expr(const TInsets& V)
			{
				return Record("Dcl::TInsets", V.Left, V.Top, V.Right, V.Bottom);
			}

			std::string Expr(const TFormListColumn& V)
			{
				return Record("Dcl::TFormListColumn", V.Text, V.Width, V.Alignment, V.SortIndicator);
			}

			std::string Expr(const TFormListItem& V)
			{
				return Record("Dcl::TFormListItem", V.Key, V.Text, V.GroupKey, V.ImageIndex, V.SubItems, V.Enabled);
			}

			std::string Expr(const TFormListGroup& V)
			{
				return Record("Dcl::TFormListGroup", V.Key, V.Text, V.Collapsible, V.Collapsed);
			}

			std::string Expr(const TFormFileDialogFilter& V)
			{
				return Record("Dcl::TFormFileDialogFilter", V.Caption, V.Pattern);
			}

			std::string Expr(const TFormStatusBarPanel& V)
			{
				return Record("Dcl::TFormStatusBarPanel", V.Text, V.Width, V.Kind, V.Bevel, V.Control);
			}

			std::string Expr(const TComboExItem& V)
			{
				return Record("Dcl::TComboExItem", V.Caption, V.ImageIndex, V.SelectedImageIndex, V.OverlayImageIndex, V.Indent);
			}

			std::string Expr(const TGridTrack& V)
			{
				return Record("Dcl::TGridTrack", V.SizeStyle, V.Value);
			}

			std::string Expr(const TDataGridColumn& V)
			{
				return Record("Dcl::TDataGridColumn", V.Caption, V.Width, V.MinWidth, V.Alignment, V.Visible, V.Frozen, V.Field, V.Kind, V.Format,
					V.WordWrap, V.Editor, V.Presentation, V.Footer, V.FooterText, V.Enabled, V.Selectable, V.Empty, V.VerticalHeader, V.AllowFilter,
					V.ImageField, V.Hint);
			}

			std::string Expr(const THeaderSection& V)
			{
				return Record("Dcl::THeaderSection", V.Text, V.Width, V.MinWidth, V.MaxWidth, V.Alignment, V.ImageIndex, V.AllowClick);
			}

			std::string Expr(const TValueItemProp& V)
			{
				return Record("Dcl::TValueItemProp", V.Key, V.EditMask, V.EditStyle, V.PickList, V.ReadOnly);
			}

			std::string Expr(const TGesturePoint& V)
			{
				return Record("Dcl::TGesturePoint", V.X, V.Y);
			}

			std::string Expr(const TGestureDefinition& V)
			{
				return Record("Dcl::TGestureDefinition", V.GestureID, V.Name, V.Deviation, V.ErrorMargin, V.Points);
			}

			std::string Expr(const TTrendSeriesStyle& V)
			{
				return Record("Dcl::TTrendSeriesStyle", V.LineColor, V.FillColor, V.Filled, V.LineStyle, V.LineWidth, V.FillOpacity);
			}

			std::string Expr(const TTrendScale& V)
			{
				return Record("Dcl::TTrendScale", V.Mode, V.Minimum, V.Maximum);
			}

			std::string Expr(const TTrendReferenceLine& V)
			{
				return Record("Dcl::TTrendReferenceLine", V.Percent, V.LineColor, V.Label, V.LabelColor);
			}

			std::string Expr(const TPngImageView& V)
			{
				return Record("Dcl::TPngImageView", V.Width, V.Height, V.Png);
			}

			std::string Expr(const TColorIconView& V)
			{
				return Record("Dcl::TColorIconView", V.Width, V.Height, V.Format, V.Pixels, V.AndMask);
			}

			std::string Expr(const TMonochromeIconView& V)
			{
				return Record("Dcl::TMonochromeIconView", V.Width, V.Height, V.AndMask, V.XorMask);
			}

			std::string Expr(const TBitmapImageView& V)
			{
				return Record("Dcl::TBitmapImageView", V.Width, V.Height, V.Alpha, V.Pixels, V.Mask);
			}

			std::string Expr(const TFormStringList& V)
			{
				return "Dcl::TFormStringList{ " + Sequence(V.GetValues(), "std::vector<std::string_view>") + " }";
			}

			std::string Expr(const TStringList& V)
			{
				return "Dcl::TStringList{ " + Sequence(V.GetValues(), "std::vector<std::wstring_view>") + " }";
			}

			std::string Expr(const TFormListColumnCollection& V)
			{
				return "Dcl::TFormListColumnCollection{ " + Sequence(V.GetValues(), "std::vector<Dcl::TFormListColumn>") + " }";
			}

			std::string Expr(const TFormListItemCollection& V)
			{
				return "Dcl::TFormListItemCollection{ " + Sequence(V.GetValues(), "std::vector<Dcl::TFormListItem>") + " }";
			}

			std::string Expr(const TFormListGroupCollection& V)
			{
				return "Dcl::TFormListGroupCollection{ " + Sequence(V.GetValues(), "std::vector<Dcl::TFormListGroup>") + " }";
			}

			std::string Expr(const TFormFileDialogFilterCollection& V)
			{
				return "Dcl::TFormFileDialogFilterCollection{ " + Sequence(V.GetValues(), "std::vector<Dcl::TFormFileDialogFilter>") + " }";
			}

			std::string Expr(const TFormStatusBarPanelCollection& V)
			{
				return "Dcl::TFormStatusBarPanelCollection{ " + Sequence(V.GetValues(), "std::vector<Dcl::TFormStatusBarPanel>") + " }";
			}

			std::string Expr(const TComboExItems& V)
			{
				return "Dcl::TComboExItems{ " + Sequence(V.GetValues(), "std::vector<Dcl::TComboExItem>") + " }";
			}

			std::string Expr(const TGridTracks& V)
			{
				return "Dcl::TGridTracks{ " + Sequence(V.GetValues(), "std::vector<Dcl::TGridTrack>") + " }";
			}

			std::string Expr(const TDataGridColumns& V)
			{
				return "Dcl::TDataGridColumns{ " + Sequence(V.GetValues(), "std::vector<Dcl::TDataGridColumn>") + " }";
			}

			std::string Expr(const THeaderSections& V)
			{
				return "Dcl::THeaderSections{ " + Sequence(V.GetValues(), "std::vector<Dcl::THeaderSection>") + " }";
			}

			std::string Expr(const TValueItemProps& V)
			{
				return "Dcl::TValueItemProps{ " + Sequence(V.GetValues(), "std::vector<Dcl::TValueItemProp>") + " }";
			}

			std::string Expr(const TGestureDefinitions& V)
			{
				return "Dcl::TGestureDefinitions{ " + Sequence(V.GetValues(), "std::vector<Dcl::TGestureDefinition>") + " }";
			}

			std::string Expr(const TDocumentReference& V)
			{
				if (!V.Module.empty())
					return Record("Dcl::TDocumentReference", V.Module, V.Path);
				return V.Id ? Record("Dcl::TDocumentReference", *V.Id) : "Dcl::TDocumentReference{}";
			}

			std::string Expr(const TIndexSet& V)
			{
				return Sequence(V.GetValues(), "Dcl::TIndexSet");
			}

			std::string Expr(std::span<const std::byte> Bytes)
			{
				if (Bytes.empty())
					return "std::span<const std::byte>{}";
				if (Data_)
				{
					const auto Offset = TFormData::Append(Data_->Binary, { reinterpret_cast<const char*>(Bytes.data()), Bytes.size() });
					return "std::as_bytes(std::span<const char>(BinaryData + " + std::to_string(Offset) + ", " + std::to_string(Bytes.size()) + "))";
				}
				const auto Name = "Plane_" + std::to_string(Next_++);
				if (Bytes.size() > 1024)
				{
					Declarations_ += ByteReader(Name, { reinterpret_cast<const char*>(Bytes.data()), Bytes.size() });
					return "std::as_bytes(std::span<const char>(" + Name + "()))";
				}
				Declarations_ += "\n\t\tinline constexpr unsigned char " + Name + "[] = {";
				for (std::size_t I = 0; I < Bytes.size(); ++I)
				{
					if (I % 24 == 0)
						Declarations_ += "\n\t\t\t";
					Declarations_ += std::to_string(std::to_integer<unsigned>(Bytes[I])) + ", ";
				}
				Declarations_ += "\n\t\t};\n";
				return "std::as_bytes(std::span(" + Name + "))";
			}

			std::string Expr(const TImageCollection& V)
			{
				if (!V.GetCount())
					return "Dcl::TImageCollection{}";
				std::string S = "Dcl::TImageCollection{ std::vector<Dcl::TImageAsset>{ ";
				for (std::size_t I = 0; I < V.GetCount(); ++I)
				{
					const auto& A = V.GetAsset(I);
					S += "Dcl::TImageAsset{ std::vector<Dcl::TImageEntry>{ ";
					for (std::size_t J = 0; J < A.GetVariantCount(); ++J)
						S += "Dcl::TImageEntry{ " + Alternative(A.GetVariant(J).GetSource()) + " }, ";
					S += "} }, ";
				}
				return S + "} }";
			}

			std::string Value(const TFormValue& V)
			{
				if (const auto* Integer = std::get_if<std::int64_t>(&V))
					return *Integer == (std::numeric_limits<std::int64_t>::min)() ? "(std::numeric_limits<std::int64_t>::min)()"
																				  : "std::int64_t{ " + std::to_string(*Integer) + "LL }";
				if (const auto* Text = std::get_if<std::string>(&V))
					return "std::string{ " + Expr(*Text) + " }";
				if (const auto* Line = std::get_if<TOptionalTrendReferenceLine>(&V))
					return "Dcl::TOptionalTrendReferenceLine{ " + Expr(*Line) + " }";
				return Alternative(V);
			}

			std::size_t Document(const TFormDocument& Doc)
			{
				const auto [It, Inserted] = Definitions_.try_emplace(&Doc, Definitions_.size());
				if (!Inserted)
					return It->second;
				const auto Index = It->second;
				const auto Name = "CaptureBase_" + std::to_string(Index);
				const auto& D = Doc.GetData();
				bool UsesFrames = false;
				std::string Body = "\t\t\tDcl::TFormDocument Document;\n\t\t\tauto& Data = Document.GetData();\n\t\t\tData.Root = " + Expr(D.Root) +
					";\n\t\t\tData.Nodes.reserve(" + std::to_string(D.Nodes.size()) + ");\n";
				for (const auto& [Key, File] : D.Modules)
					Body += "\t\t\tData.Modules.emplace(" + Expr(Key) + ", " + Expr(File) + ");\n";
				// Normalization supplies inherited defaults on every node. Store each distinct property once.
				std::map<std::pair<std::string, std::string>, std::size_t> PropertyIndices;
				std::vector<std::vector<std::size_t>> NodeProperties;
				std::string Properties;
				for (const auto& Node : D.Nodes)
				{
					auto& Indices = NodeProperties.emplace_back();
					for (const auto& Property : Node.Properties)
					{
						auto [Entry, Added] =
							PropertyIndices.try_emplace(std::make_pair(Property.Name, Value(Property.Value)), PropertyIndices.size());
						Indices.push_back(Entry->second);
						if (Added)
							Properties += "\t\t\tProperties.emplace_back(" + Expr(Property.Name) + ", " + Entry->first.second + ");\n";
					}
				}
				if (!Properties.empty())
				{
					Body += "\t\t\tstd::vector<Dcl::TFormProperty> Properties;\n\t\t\tProperties.reserve(" + std::to_string(PropertyIndices.size()) +
						");\n" + Properties;
				}
				for (std::size_t I = 0; I < D.Nodes.size(); ++I)
				{
					const auto& N = D.Nodes[I];
					Body += "\t\t\t{\n\t\t\t\tauto& Node = Data.Nodes.emplace_back();\n";
					auto Write = [&](std::string Field, std::string Expression)
					{
						Body += "\t\t\t\t" + Field + " = " + Expression + ";\n";
					};
					Write("Node.Id", Expr(N.Id));
					Write("Node.Class", Expr(N.Class));
					Write("Node.Name", Expr(N.Name));
					if (N.HasParent)
						Write("Node.HasParent", "true");
					if (N.Parent.Id)
						Write("Node.Parent", Expr(N.Parent));
					if (!N.Components.empty())
						Write("Node.Components", Sequence(N.Components, ""));
					if (!N.InheritedFrom.empty())
						Write("Node.InheritedFrom", Expr(N.InheritedFrom));
					if (!N.Properties.empty())
					{
						Body += "\t\t\t\tNode.Properties.reserve(" + std::to_string(N.Properties.size()) + ");\n\t\t\t\tfor (const auto Index : {";
						for (std::size_t J = 0; J < NodeProperties[I].size(); ++J)
						{
							if (J && J % 20 == 0)
								Body += "\n\t\t\t\t\t";
							Body += " " + std::to_string(NodeProperties[I][J]);
							if (J + 1 < NodeProperties[I].size())
								Body += ",";
						}
						Body += " })\n\t\t\t\t\tNode.Properties.push_back(Properties[Index]);\n";
					}
					for (const auto& E : N.Events)
					{
						Body += "\t\t\t\tNode.Events.emplace_back(" + Expr(E.Name) + ", " + Expr(E.Symbol) + ");\n";
						if (!E.ReceiverId.empty())
							Write("Node.Events.back().ReceiverId", Expr(E.ReceiverId));
					}
					if (N.Frame)
					{
						const auto& F = *N.Frame;
						Body += "\t\t\t\tauto& Frame = Node.Frame.emplace();\n";
						Write("Frame.File", Expr(F.File));
						Write("Frame.SourcePath", "std::filesystem::path(" + Expr(F.SourcePath.native()) + ")");
						UsesFrames = true;
						Write("Frame.Definition", "Frames[" + std::to_string(Document(*F.Definition) - 1) + "]");
						Write("Frame.InstanceIds", Sequence(F.InstanceIds, ""));
						Write("Frame.OwnerPaths", Sequence(F.OwnerPaths, ""));
					}
					Body += "\t\t\t}\n";
				}
				for (const auto& Z : D.ZOrder)
					Body += "\t\t\tData.ZOrder.emplace_back(" + Expr(Z.Container) + ").Children = " + Sequence(Z.Children, "") + ";\n";
				Declarations_ += "\n\t\tinline Dcl::TFormDocument " + Name + "(";
				if (Index && UsesFrames)
					Declarations_ += "std::span<const std::shared_ptr<const Dcl::TFormDocument>> Frames";
				Declarations_ += ")\n\t\t{\n";
				if (!Index && UsesFrames)
				{
					// Each load owns its definitions. All instances of one frame share the same immutable document.
					Declarations_ += "\t\t\tstd::vector<std::shared_ptr<const Dcl::TFormDocument>> Frames(" +
						std::to_string(Definitions_.size() - 1) + ");\n" + FrameInitializers_;
				}
				Declarations_ += Body + "\t\t\treturn Document;\n\t\t}\n";
				if (Index)
				{
					FrameInitializers_ += "\t\t\tFrames[" + std::to_string(Index - 1) + "] = std::make_shared<const Dcl::TFormDocument>(" + Name +
						(UsesFrames ? "(Frames));\n" : "());\n");
				}
				return Index;
			}

		public:
			explicit TDocumentWriter(TFormData* Data)
				: Data_(Data)
			{
			}

#include "compiled_writer.inc"
		};
	}

	std::string RenderCompiled(const Dcl::TFormDocument& Doc, const Dcl::TFormComponentSet& Components, TFormData* Data)
	{
		return TDocumentWriter{ Data }.Compiled(Doc, Components);
	}

}
